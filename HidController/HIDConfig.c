/***************************************************************************
 *   Copyright (C) 2024 WiiStation                                         *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 ***************************************************************************/

// USB HID controller configuration: ini parser and built-in table.
// See HIDConfig.h for the ini dialects.

#include <stdlib.h>
#include <string.h>
#include "HIDConfig.h"
#include "HID_controllers.h"

#ifndef offsetof
#define offsetof(type, member) ((size_t)&(((type*)0)->member))
#endif

typedef struct
{
    size_t      offset;     // offset of the layout in struct Controller
    const char *wsKey;      // WiiStation key
    const char *ninKey;     // Nintendont key, used when wsKey is absent
} hidLayoutKey;

static const hidLayoutKey HIDLayoutKeys[] =
{
    { offsetof(controller, Power),  "Power",        "Power" },
    { offsetof(controller, A),      INI_KYY_A,      "B" },     // PSX Square
    { offsetof(controller, B),      INI_KYY_B,      "A" },     // PSX Cross
    { offsetof(controller, X),      INI_KYY_X,      "X" },     // PSX Circle
    { offsetof(controller, Y),      INI_KYY_Y,      "Y" },     // PSX Triangle
    { offsetof(controller, ZL),     INI_KYY_ZL,     "ZL" },
    { offsetof(controller, L),      INI_KYY_L2,     "L" },
    { offsetof(controller, R),      INI_KYY_R2,     "R" },
    { offsetof(controller, L1),     INI_KYY_L1,     NULL },
    { offsetof(controller, R1),     INI_KYY_R1,     "Z" },
    { offsetof(controller, S),      INI_KYY_START,  "S" },
    { offsetof(controller, Select), INI_KYY_SELECT, NULL },
    { offsetof(controller, Left),   INI_KYY_LEFT,   "Left" },
    { offsetof(controller, Down),   INI_KYY_DOWN,   "Down" },
    { offsetof(controller, Right),  INI_KYY_RIGHT,  "Right" },
    { offsetof(controller, Up),     INI_KYY_UP,     "Up" },
};

static const hidLayoutKey HIDDiagonalKeys[] =
{
    { offsetof(controller, RightUp),   INI_KYY_RIGHT_UP,   NULL },
    { offsetof(controller, DownRight), INI_KYY_DOWN_RIGHT, NULL },
    { offsetof(controller, DownLeft),  INI_KYY_DOWN_LEFT,  NULL },
    { offsetof(controller, UpLeft),    INI_KYY_UP_LEFT,    NULL },
};

static const hidLayoutKey HIDStickKeys[] =
{
    { offsetof(controller, StickX),  INI_KYY_STICKX,  NULL },
    { offsetof(controller, StickY),  INI_KYY_STICKY,  NULL },
    { offsetof(controller, CStickX), INI_KYY_CSTICKX, NULL },
    { offsetof(controller, CStickY), INI_KYY_CSTICKY, NULL },
};

#define ARRAY_COUNT(a) (sizeof(a) / sizeof((a)[0]))

// Find "<EntryName>=" at the start of a line and return the text after '='.
// Anchoring on the start of the line keeps "StickX" from matching "CStickX",
// "Rumble" from matching "RumbleType" and "A" from matching anything else.
static const char *ConfigFindEntry(const char *Data, const char *EntryName)
{
    size_t len = strlen(EntryName);
    const char *str = Data;
    while ((str = strstr(str, EntryName)) != NULL)
    {
        if ((str == Data || str[-1] == '\n') && str[len] == '=')
            return str + len + 1;
        str += len;
    }
    return NULL;
}

static const char *ConfigLineEnd(const char *str)
{
    const char *end = strchr(str, '\n');
    return end ? end : str + strlen(str);
}

// Read the Index-th comma separated number of an entry.
static u32 ConfigGetField(const char *Data, const char *EntryName, u32 Index, int Base)
{
    const char *str = ConfigFindEntry(Data, EntryName);
    if (str == NULL)
        return 0;

    const char *strEnd = ConfigLineEnd(str);
    while (Index--)
    {
        str = memchr(str, ',', strEnd - str);
        if (str == NULL)
            return 0;
        str++;
    }
    return strtoul(str, NULL, Base);
}

u32 HIDConfigGetHex(const char *Data, const char *EntryName, u32 Index)
{
    return ConfigGetField(Data, EntryName, Index, 16);
}

static u32 ConfigGetDec(const char *Data, const char *EntryName, u32 Index)
{
    return ConfigGetField(Data, EntryName, Index, 10);
}

static void ConfigGetLayout(const char *Data, const hidLayoutKey *key, controller *c)
{
    layout *l = (layout*)((u8*)c + key->offset);
    const char *name = key->wsKey;
    if (ConfigFindEntry(Data, name) == NULL && key->ninKey != NULL)
        name = key->ninKey;
    l->Offset = HIDConfigGetHex(Data, name, 0);
    l->Mask   = HIDConfigGetHex(Data, name, 1);
}

static void ConfigGetBytes(const char *Data, const char *EntryName, u8 *Out, u32 Len)
{
    const char *str = ConfigFindEntry(Data, EntryName);
    u32 i;
    if (str == NULL)
        return;
    const char *strEnd = ConfigLineEnd(str);
    for (i = 0; i < Len && str != NULL && str < strEnd; ++i)
    {
        Out[i] = strtoul(str, NULL, 16);
        str = memchr(str, ',', strEnd - str);
        if (str) str++;
    }
}

static void HIDComputeDPADMask(controller *c)
{
    if( c->DPAD &&    //DPAD == 1 and all offsets the same
        c->Left.Offset == c->Down.Offset &&
        c->Left.Offset == c->Right.Offset &&
        c->Left.Offset == c->Up.Offset &&
        c->Left.Offset == c->RightUp.Offset &&
        c->Left.Offset == c->DownRight.Offset &&
        c->Left.Offset == c->DownLeft.Offset &&
        c->Left.Offset == c->UpLeft.Offset )
    {
        c->DPADMask = c->Left.Mask | c->Down.Mask | c->Right.Mask | c->Up.Mask
            | c->RightUp.Mask | c->DownRight.Mask | c->DownLeft.Mask | c->UpLeft.Mask;    //mask is all the used bits ored togather
        if ((c->DPADMask & 0xF0) == 0)    //if hi nibble isnt used
            c->DPADMask = 0x0F;           //use all bits in low nibble
        if ((c->DPADMask & 0x0F) == 0)    //if low nibble isnt used
            c->DPADMask = 0xF0;           //use all bits in hi nibble
    }
    else
        c->DPADMask = 0xFFFF;    //check all the bits
}

static int RumbleValid(u32 DataLen, u32 Transfers, u32 TransferLen)
{
    return DataLen > 0 && DataLen <= HID_RUMBLE_DATA_MAX
        && Transfers > 0 && TransferLen > 0
        && Transfers * TransferLen <= DataLen;
}

int HIDConfigParse(const char *Data, u32 DeviceVID, u32 DevicePID, controller *out, hidRumbleConfig *rumble)
{
    controller c;
    u32 i;
    memset(&c, 0, sizeof(c));
    if (rumble)
        memset(rumble, 0, sizeof(*rumble));

    c.VID = HIDConfigGetHex(Data, INI_KYY_VID, 0);
    c.PID = HIDConfigGetHex(Data, INI_KYY_PID, 0);
    if (c.VID != DeviceVID || c.PID != DevicePID)
        return 0;

    c.DPAD       = HIDConfigGetHex(Data, INI_KYY_DPAD, 0);
    c.DigitalLR  = HIDConfigGetHex(Data, INI_KYY_DIGITAl_LR, 0);
    c.Polltype   = HIDConfigGetHex(Data, INI_KYY_POLL_TYPE, 0);
    c.MultiIn    = HIDConfigGetHex(Data, INI_KYY_MULTI_IN, 0);
    if (c.MultiIn)
        c.MultiInValue = HIDConfigGetHex(Data, INI_KYY_MULTI_IN_VAL, 0);

    if (c.DPAD > 1)
        return 0;   // invalid DPAD value

    for (i = 0; i < ARRAY_COUNT(HIDLayoutKeys); ++i)
        ConfigGetLayout(Data, &HIDLayoutKeys[i], &c);

    if (c.DPAD)
    {
        for (i = 0; i < ARRAY_COUNT(HIDDiagonalKeys); ++i)
            ConfigGetLayout(Data, &HIDDiagonalKeys[i], &c);
    }
    HIDComputeDPADMask(&c);

    for (i = 0; i < ARRAY_COUNT(HIDStickKeys); ++i)
    {
        stickLayout *s = (stickLayout*)((u8*)&c + HIDStickKeys[i].offset);
        s->Offset   = HIDConfigGetHex(Data, HIDStickKeys[i].wsKey, 0);
        s->DeadZone = (s8)HIDConfigGetHex(Data, HIDStickKeys[i].wsKey, 1);
        s->Radius   = ConfigGetDec(Data, HIDStickKeys[i].wsKey, 2);
        if (s->Radius == 0)
            s->Radius = 80;
        s->Radius = (u64)s->Radius * 1280 / (128 - s->DeadZone);    //adjust for DeadZone
    }

    c.LAnalog = HIDConfigGetHex(Data, INI_KYY_LANALOG, 0);
    c.RAnalog = HIDConfigGetHex(Data, INI_KYY_RANALOG, 0);

    if (rumble && HIDConfigGetHex(Data, INI_KYY_RUMBLE, 0))
    {
        rumble->Type        = HIDConfigGetHex(Data, INI_KYY_RUMBLE_TYPE, 0);
        rumble->DataLen     = HIDConfigGetHex(Data, INI_KYY_RUMBLE_DATA_LEN, 0);
        rumble->Transfers   = HIDConfigGetHex(Data, INI_KYY_RUMBLE_TRANS, 0);
        rumble->TransferLen = HIDConfigGetHex(Data, INI_KYY_RUMBLE_TRANS_LEN, 0);
        if (RumbleValid(rumble->DataLen, rumble->Transfers, rumble->TransferLen))
        {
            ConfigGetBytes(Data, INI_KYY_RUMBLE_DATA_ON, rumble->On, rumble->DataLen);
            ConfigGetBytes(Data, INI_KYY_RUMBLE_DATA_OFF, rumble->Off, rumble->DataLen);
            rumble->Enabled = 1;
        }
    }

    memcpy(out, &c, sizeof(c));
    return 1;
}

int HIDConfigGetBuiltin(u32 DeviceVID, u32 DevicePID, controller *out, hidRumbleConfig *rumble)
{
    u32 i;
    const controller *c = NULL;

    for (i = 0; i < ARRAY_COUNT(DefControllers); ++i)
    {
        if (DefControllers[i].VID == DeviceVID && DefControllers[i].PID == DevicePID)
        {
            c = &DefControllers[i];
            break;
        }
    }
    if (c == NULL)
        return 0;

    if (out)
        memcpy(out, c, sizeof(controller));

    if (rumble)
    {
        memset(rumble, 0, sizeof(*rumble));
        for (i = 0; i < ARRAY_COUNT(DefRumble); ++i)
        {
            const kernelRumble *r = &DefRumble[i];
            if (r->VID == DeviceVID && r->PID == DevicePID
                && RumbleValid(r->RumbleDataLen, r->RumbleTransfers, r->RumbleTransferLen))
            {
                rumble->Enabled     = 1;
                rumble->Type        = r->RumbleType;
                rumble->DataLen     = r->RumbleDataLen;
                rumble->Transfers   = r->RumbleTransfers;
                rumble->TransferLen = r->RumbleTransferLen;
                memcpy(rumble->On, r->RumbleDataOn, r->RumbleDataLen);
                memcpy(rumble->Off, r->RumbleDataOff, r->RumbleDataLen);
                break;
            }
        }
    }
    return 1;
}

u32 HIDConfigBuiltinCount(void)
{
    return ARRAY_COUNT(DefControllers);
}
