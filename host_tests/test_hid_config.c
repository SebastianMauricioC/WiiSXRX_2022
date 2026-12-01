/*
 * Host test for the USB HID controller configuration (HidController/HIDConfig.c).
 *
 * Build and run from the repository root:
 *   gcc -DHID_CONFIG_HOST_TEST -IHidController -o test_hid_config \
 *       host_tests/test_hid_config.c HidController/HIDConfig.c
 *   ./test_hid_config Gamecube/release/controllers [nintendont/controllerconfigs]
 *
 * Checks:
 *  - every shipped ini parses, and gives exactly the built-in table entry
 *    (so the generated HID_controllers.h matches the C parser);
 *  - Nintendont-format files are understood, with the documented mapping;
 *  - optional: every ini file in Nintendont's controllerconfigs parses.
 */
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "HIDConfig.h"

static int failures;
static int checks;

#define CHECK(cond, ...) do { checks++; if (!(cond)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static char *read_file(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    char *buf = malloc(n + 1);
    if (fread(buf, 1, n, f) != (size_t)n) n = 0;
    buf[n] = 0;
    fclose(f);
    return buf;
}

static int ends_with_ini(const char *name)
{
    size_t n = strlen(name);
    return n > 4 && (strcmp(name + n - 4, ".ini") == 0 || strcmp(name + n - 4, ".INI") == 0);
}

static int same_controller(const controller *a, const controller *b)
{
#define F(x) if (a->x != b->x) { printf("  field %s: %u != %u\n", #x, (unsigned)a->x, (unsigned)b->x); return 0; }
#define L(x) F(x.Offset) F(x.Mask)
#define S(x) F(x.Offset) F(x.DeadZone) F(x.Radius)
    F(VID) F(PID) F(Polltype) F(DPAD) F(DPADMask) F(DigitalLR) F(MultiIn) F(MultiInValue)
    L(Power) L(A) L(B) L(X) L(Y) L(ZL) L(Z) L(L) L(R) L(L1) L(R1) L(S) L(Select)
    L(Left) L(Down) L(Right) L(Up) L(RightUp) L(DownRight) L(DownLeft) L(UpLeft)
    S(StickX) S(StickY) S(CStickX) S(CStickY) F(LAnalog) F(RAnalog)
#undef F
#undef L
#undef S
    return 1;
}

static void test_shipped_dir(const char *dir)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int files = 0;
    CHECK(d != NULL, "cannot open %s", dir);
    if (!d) return;
    while ((e = readdir(d)) != NULL)
    {
        if (!ends_with_ini(e->d_name)) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        char *data = read_file(path);
        unsigned vid = HIDConfigGetHex(data, "VID", 0), pid = HIDConfigGetHex(data, "PID", 0);
        char expect[16];
        snprintf(expect, sizeof(expect), "%04X_%04X.ini", vid, pid);
        CHECK(strcmp(expect, e->d_name) == 0, "%s: file name does not match VID/PID (%s)", e->d_name, expect);

        controller parsed, builtin;
        hidRumbleConfig rp, rb;
        CHECK(HIDConfigParse(data, vid, pid, &parsed, &rp), "%s: does not parse", e->d_name);
        CHECK(HIDConfigGetBuiltin(vid, pid, &builtin, &rb), "%s: not in the built-in table", e->d_name);
        CHECK(same_controller(&parsed, &builtin), "%s: built-in entry differs from the ini", e->d_name);
        CHECK(rp.Enabled == rb.Enabled && (!rp.Enabled ||
              (rp.DataLen == rb.DataLen && rp.Type == rb.Type && rp.Transfers == rb.Transfers &&
               rp.TransferLen == rb.TransferLen && !memcmp(rp.On, rb.On, rp.DataLen) && !memcmp(rp.Off, rb.Off, rp.DataLen))),
              "%s: built-in rumble differs from the ini", e->d_name);
        /* every controller must have at least the face buttons and Start */
        CHECK(parsed.A.Mask && parsed.B.Mask && parsed.X.Mask && parsed.Y.Mask && parsed.S.Mask,
              "%s: missing face buttons or Start", e->d_name);
        CHECK(parsed.DPAD <= 1, "%s: invalid DPAD", e->d_name);
        free(data);
        files++;
    }
    closedir(d);
    CHECK(files > 0, "no ini files in %s", dir);
    CHECK((u32)files == HIDConfigBuiltinCount(), "built-in table has %u entries, %d ini files", HIDConfigBuiltinCount(), files);
    printf("shipped configs: %d files checked\n", files);
}

static void test_nintendont_format(void)
{
    /* Nintendont's controller_ps5.ini, CRLF line endings */
    const char *ps5 =
        "[DualSense]\r\nVID=054C\r\nPID=0CE6\r\nPolltype=1\r\nDPAD=1\r\nDigitalLR=2\r\nPower=9,10\r\n"
        "A=8,40\r\nB=8,20\r\nX=8,80\r\nY=8,10\r\nZ=9,02\r\nL=9,04\r\nR=9,08\r\nS=9,20\r\n"
        "Left=8,06\r\nDown=8,04\r\nRight=8,02\r\nUp=8,00\r\nRightUp=8,01\r\nDownRight=8,03\r\nDownLeft=8,05\r\nUpLeft=8,07\r\n"
        "StickX=1\r\nStickY=2\r\nCStickX=3\r\nCStickY=4\r\nLAnalog=5\r\nRAnalog=6";
    controller c;
    CHECK(HIDConfigParse(ps5, 0x054C, 0x0CE6, &c, NULL), "Nintendont PS5 ini does not parse");
    CHECK(c.A.Offset == 8 && c.A.Mask == 0x20, "Square must come from Nintendont B (got %u,%X)", c.A.Offset, c.A.Mask);
    CHECK(c.B.Offset == 8 && c.B.Mask == 0x40, "Cross must come from Nintendont A");
    CHECK(c.X.Mask == 0x80 && c.Y.Mask == 0x10, "Circle/Triangle from Nintendont X/Y");
    CHECK(c.R1.Offset == 9 && c.R1.Mask == 0x02, "R1 must come from Nintendont Z");
    CHECK(c.L.Mask == 0x04 && c.R.Mask == 0x08, "L2/R2 from Nintendont L/R");
    CHECK(c.S.Offset == 9 && c.S.Mask == 0x20, "Start from Nintendont S");
    CHECK(c.L1.Mask == 0 && c.Select.Mask == 0, "Nintendont files have no L1/Select");
    CHECK(c.Power.Offset == 9 && c.Power.Mask == 0x10, "Power");
    CHECK(c.DPADMask == 0x0F, "hat D-pad mask (got %X)", c.DPADMask);
    CHECK(c.StickX.Offset == 1 && c.StickX.Radius == 800, "StickX defaults (r=%u)", c.StickX.Radius);
    CHECK(c.CStickX.Offset == 3, "CStickX must not be read from StickX");
    CHECK(c.LAnalog == 5 && c.RAnalog == 6, "analog triggers");

    /* A Nintendont file completed with WiiStation keys */
    const char *mixed =
        "VID=054C\nPID=0CE6\nPolltype=1\nDPAD=1\nA=8,40\nB=8,20\nKeyA=8,10\nKeyL1=9,01\nKeySelect=9,10\nZ=9,02\n";
    CHECK(HIDConfigParse(mixed, 0x054C, 0x0CE6, &c, NULL), "mixed file does not parse");
    CHECK(c.A.Mask == 0x10, "KeyA wins over Nintendont B");
    CHECK(c.B.Mask == 0x40, "Nintendont A still gives Cross");
    CHECK(c.L1.Offset == 9 && c.L1.Mask == 0x01 && c.Select.Mask == 0x10, "KeyL1/KeySelect added");

    /* wrong device */
    CHECK(!HIDConfigParse(ps5, 0x054C, 0x05C4, &c, NULL), "VID/PID mismatch must be rejected");

    /* keys are matched at the start of a line only */
    const char *order = "VID=1\nPID=2\nCStickX=7,0,0\nStickX=3,10,100\nRumbleType=1\nRumble=0\n";
    CHECK(HIDConfigParse(order, 1, 2, &c, NULL), "ordering test does not parse");
    CHECK(c.StickX.Offset == 3 && c.StickX.DeadZone == 0x10, "StickX read from CStickX line");
    CHECK(c.StickX.Radius == 100 * 1280 / (128 - 0x10), "stick radius adjusted for dead zone");
    CHECK(HIDConfigGetHex(order, "Rumble", 0) == 0, "Rumble read from RumbleType line");

    /* trailing comments, as in Nintendont's Logitech F310 file */
    const char *comment = "VID=046D\nPID=C216\nDigitalLR=1 # digital only\nA=4,20\n";
    CHECK(HIDConfigParse(comment, 0x046D, 0xC216, &c, NULL) && c.DigitalLR == 1 && c.B.Mask == 0x20, "trailing comment");

    /* rumble data */
    const char *rumble = "VID=1\nPID=2\nRumble=1\nRumbleType=1\nRumbleDataLen=06\nRumbleDataOn=05,01,00,00,FF,FF\n"
                         "RumbleDataOff=05,01,00,00,00,00\nRumbleTransferLen=06\nRumbleTransfers=1\n";
    hidRumbleConfig r;
    CHECK(HIDConfigParse(rumble, 1, 2, &c, &r) && r.Enabled && r.DataLen == 6 && r.On[4] == 0xFF && r.Off[4] == 0, "rumble");
    const char *badRumble = "VID=1\nPID=2\nRumble=1\nRumbleDataLen=2\nRumbleTransferLen=6\nRumbleTransfers=1\nRumbleDataOn=1\n";
    CHECK(HIDConfigParse(badRumble, 1, 2, &c, &r) && !r.Enabled, "inconsistent rumble sizes must be ignored");

    /* invalid DPAD */
    CHECK(!HIDConfigParse("VID=1\nPID=2\nDPAD=2\n", 1, 2, &c, NULL), "DPAD=2 must be rejected");

    /* unknown device has no built-in config */
    CHECK(!HIDConfigGetBuiltin(0xFFFF, 0xFFFF, &c, NULL), "unknown device");
}

static void test_nintendont_dir(const char *dir)
{
    DIR *d = opendir(dir);
    struct dirent *e;
    int files = 0;
    CHECK(d != NULL, "cannot open %s", dir);
    if (!d) return;
    while ((e = readdir(d)) != NULL)
    {
        if (!ends_with_ini(e->d_name)) continue;
        char path[512];
        snprintf(path, sizeof(path), "%s/%s", dir, e->d_name);
        char *data = read_file(path);
        unsigned vid = HIDConfigGetHex(data, "VID", 0), pid = HIDConfigGetHex(data, "PID", 0);
        controller c;
        CHECK(HIDConfigParse(data, vid, pid, &c, NULL), "Nintendont %s does not parse", e->d_name);
        CHECK(c.B.Mask && c.S.Mask, "Nintendont %s: Cross/Start missing", e->d_name);
        CHECK(HIDConfigGetBuiltin(vid, pid, NULL, NULL), "Nintendont %s (%04X_%04X) has no built-in entry", e->d_name, vid, pid);
        free(data);
        files++;
    }
    closedir(d);
    printf("Nintendont configs: %d files checked\n", files);
}

int main(int argc, char **argv)
{
    test_nintendont_format();
    if (argc > 1) test_shipped_dir(argv[1]);
    if (argc > 2) test_nintendont_dir(argv[2]);
    printf("%d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
