/***************************************************************************
 *   Copyright (C) 2024 WiiStation                                         *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 *                                                                         *
 *   This program is distributed in the hope that it will be useful,       *
 *   but WITHOUT ANY WARRANTY; without even the implied warranty of        *
 *   MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the         *
 *   GNU General Public License for more details.                          *
 *                                                                         *
 *   You should have received a copy of the GNU General Public License     *
 *   along with this program; if not, write to the                         *
 *   Free Software Foundation, Inc.,                                       *
 *   51 Franklin Street, Fifth Floor, Boston, MA 02111-1307 USA.           *
 ***************************************************************************/

#include <ogc/machine/processor.h>
#include <ogc/lwp.h>
#include "KernelHID.h"
#include "usb.h"
#include "../Gamecube/DEBUG.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef DEBUG_HID
#define dbgprintf(...)
#else
extern int dbgprintf( const char *fmt, ...);
#endif

//static u8 *kb_input = (u8*)0x93026C60;

#define GetDeviceChange 1
#define GetDeviceParameters 3
#define AttachFinish 6
#define ResumeDevice 16
#define ControlMessage 18
#define InterruptMessage 19

static const u8 ss_led_pattern[8] = {0x0, 0x02, 0x04, 0x08, 0x10, 0x12, 0x14, 0x18};

static s32 HIDHandle = -1;
static u32 PS3LedSet = 0;
static u32 ControllerID  = 0;
static u32 KeyboardID  = 0;
static u32 bEndpointAddressController = 0;
static u32 bEndpointAddressKeyboard = 0;
static u32 wMaxPacketSize = 0;
static u32 MemPacketSize = 0;
static u8 *Packet = (u8*)NULL;

static u32 RumbleType = 0;
static u32 RumbleEnabled = 0;
static u32 bEndpointAddressOut = 0;
static u8 *RawRumbleDataOn = NULL;
static u8 *RawRumbleDataOff = NULL;
static u32 RawRumbleDataLen = 0;
static u32 RumbleTransferLen = 0;
static u32 RumbleTransfers = 0;

static const unsigned char rawData[] =
{
    0x01, 0x00, 0xFF, 0x00, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x02, 0xFF, 0x27, 0x10, 0x00, 0x32,
    0xFF, 0x27, 0x10, 0x00, 0x32, 0xFF, 0x27, 0x10, 0x00, 0x32, 0xFF, 0x27, 0x10, 0x00, 0x32, 0x00,
    0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
    0x00,
//    0x01,                         /* ??? */
//    0x00,                         /* Padding */
//    0xFF, 0x00, 0xFF, 0x00,       /* Rumble (r, r, l, l) */
//    0x00, 0x00, 0x00, 0x00,       /* Padding */
//    0x02,                         /* LED_1 = 0x02, LED_2 = 0x04, ... */
//    0xFF, 0x27, 0x10, 0x00, 0x32, /* LED_4 */
//    0xFF, 0x27, 0x10, 0x00, 0x32, /* LED_3 */
//    0xFF, 0x27, 0x10, 0x00, 0x32, /* LED_2 */
//    0xFF, 0x27, 0x10, 0x00, 0x32, /* LED_1 */
//    0x00, 0x00, 0x00, 0x00, 0x00  /* LED_5 (not soldered) */
};

static u8 *ps3buf = (u8*)NULL;
static u8 *gcbuf = (u8*)NULL;
static u8 *kbbuf = (u8*)NULL;

typedef void (*HIDReadFunc)();
static HIDReadFunc HIDRead = NULL;

typedef void (*RumbleFunc)(u32 Enable);
static RumbleFunc HIDRumble = NULL;

static usb_device_entry *AttachedDevices = NULL;
#define ATTACHED_DEVICES_SIZE     (sizeof(usb_device_entry) * 32)

static volatile int hidRun = 0;
static lwp_t HID_Thread = LWP_THREAD_NULL;
static u64 HID_Timer = 0;
static vu32 hidread = 0, keyboardread = 0, hidchange = 0, hidattach = 0, hidattached = 0, hidwaittimer = 0;
static u32 *HIDRun();
static void HIDUpdateRegisters(u32 LoaderRequest);
static void HIDGCInit( void );
static void HIDPS3Init( void );
static void HIDPS3Read( void );
static void HIDPS4Init( void );
static void HIDIRQRead( void );
static void HIDPS3SetLED( u8 led );
static void HIDGCRumble( u32 Enable );
static void HIDPS3Rumble( u32 rumblePower );
static void HIDIRQRumble( u32 Enable );
static void HIDCTRLRumble( u32 Enable );
static void HIDPS3SetRumble( u8 duration_right, u8 power_right, u8 duration_left, u8 power_left);
static s32 HIDInterruptMessage(u32 isKBreq, u8 *Data, u32 Length, u32 Endpoint, s32 msgData);
static s32 HIDControlMessage(u32 isKBreq, u8 *Data, u32 Length, u32 RequestType, u32 Request, u32 Value, s32 msgData);

static s32 ipcCallBack(s32 result, void *usrdata);

static controller *HID_CTRL = (controller*)HID_MEM2_CTRL_ADDR;
static void *HID_Packet = (void*)HID_MEM2_PACKET_ADDR;
static vu32 MotorCommand = HID_MEM2_MOTOR_CMD;

#define HID_STATUS      HID_MEM2_STATUS
#define HID_CHANGE      HID_MEM2_CHANGE
#define HID_CFG_SIZE    HID_MEM2_CFG_SIZE
#define HID_CFG_FILE    HID_MEM2_CFG_FILE


#define READ_CONTROLLER_MSG   1
#define READ_KEYBOARD_MSG     2
#define HID_CHANGE_MSG        3
#define HID_ATTACH_MSG        4

#define HID_SET_RUMBLE        5
#define HID_SET_LEDS          6

#define USBV4_IOCTL_GETVERSION                   6 // returns 0x40001
#define USBV5_IOCTL_GETVERSION                   0 // should return 0x50001

#define USB_HEAPSIZE          32768
static s32 hId = -1;

static struct _usb_msg *comMsg = NULL;
static struct _usb_msg *read_ctrl_req = NULL;
static struct _usb_msg *write_ctrl_req = NULL;
static struct _usb_msg *read_irq_req = NULL;
static struct _usb_msg *write_irq_req = NULL;
static struct _usb_msg *read_kb_ctrl_req = NULL;
static struct _usb_msg *write_kb_ctrl_req = NULL;
static struct _usb_msg *read_kb_irq_req = NULL;
static struct _usb_msg *write_kb_irq_req = NULL;

s32 hidControllerConnected = 0;
s32 loadingControllerIni = 0;

static s32 ipcCallBack(s32 result, void *usrdata)
{
    if (!hidRun)
    {
        return 0;
    }

    struct _usb_msg *msgParam = (struct _usb_msg*)usrdata;
    if (msgParam->msgData == READ_CONTROLLER_MSG)
    {
        hidread = 1;
    }
//    else if (msgParam->msgData == READ_KEYBOARD_MSG)
//    {
//        keyboardread = 1;
//    }
    else if (msgParam->msgData == HID_CHANGE_MSG)
    {
        if (result >= 0)
        {
            hidchange = 1;
            // wipe unused device entries
            memset(&AttachedDevices[result], 0, sizeof(usb_device_entry) * (32 - result));
        }

        if (result <= 0)
        {
            hidControllerConnected = 0;
        }
    }
    else if (msgParam->msgData == HID_ATTACH_MSG)
    {
        if (result >= 0)
        {
            hidattach = 1;
        }
    }

    return 0;
}

void HIDInit( u32 ios )
{
    if (ios != 58)
    {
        #ifdef DISP_DEBUG
//        sprintf(txtbuffer, "IOS Ver is not 58\r\n");
//        writeLogFile(txtbuffer);
        #endif // DISP_DEBUG
        return;
    }

    HIDHandle = IOS_Open("/dev/usb/hid", 0 );
    if(HIDHandle < 0) return; //should never happen

    if (hId == -1 ) hId = iosCreateHeap(USB_HEAPSIZE);
    u32 *hid_ver = (u32*)iosAlloc(hId, 0x20);
    s32 checkRet = IOS_Ioctl(HIDHandle, USBV4_IOCTL_GETVERSION, NULL, 0, NULL, 0);
    if (checkRet == 0x40001)
    {
        #ifdef DISP_DEBUG
//        sprintf(txtbuffer, "HID chk V4 error\r\n");
//        writeLogFile(txtbuffer);
        #endif // DISP_DEBUG
        IOS_Close(HIDHandle);
        iosFree(hId, hid_ver);
        return;
    }

    checkRet = IOS_Ioctl(HIDHandle, USBV5_IOCTL_GETVERSION, NULL, 0, hid_ver, 0x20);
    if (checkRet  || hid_ver[0] != 0x50001)
    {
        #ifdef DISP_DEBUG
//        sprintf(txtbuffer, "HID chk V5 error %08x %05x\r\n", checkRet, hid_ver[0]);
//        writeLogFile(txtbuffer);
        #endif // DISP_DEBUG
        IOS_Close(HIDHandle);
        iosFree(hId, hid_ver);
        return;
    }
    iosFree(hId, hid_ver);

    ps3buf = (u8*)iosAlloc(hId, 64);
    gcbuf = (u8*)iosAlloc(hId, 32);
    kbbuf = (u8*)iosAlloc(hId, 32);

    comMsg = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    read_ctrl_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    write_ctrl_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    read_irq_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    write_irq_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    read_kb_ctrl_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    write_kb_ctrl_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    read_kb_irq_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    write_kb_irq_req = (struct _usb_msg*)iosAlloc(hId, sizeof(struct _usb_msg));
    memset(comMsg, 0, sizeof(struct _usb_msg));
    memset(read_ctrl_req, 0, sizeof(struct _usb_msg));
    memset(write_ctrl_req, 0, sizeof(struct _usb_msg));
    memset(read_irq_req, 0, sizeof(struct _usb_msg));
    memset(write_irq_req, 0, sizeof(struct _usb_msg));
    memset(read_kb_ctrl_req, 0, sizeof(struct _usb_msg));
    memset(write_kb_ctrl_req, 0, sizeof(struct _usb_msg));
    memset(read_kb_irq_req, 0, sizeof(struct _usb_msg));
    memset(write_kb_irq_req, 0, sizeof(struct _usb_msg));

    hidattached = 0;
    hidwaittimer = 0;
    AttachedDevices = (struct usb_device_entry*)iosAlloc(hId, ATTACHED_DEVICES_SIZE);
    memset(AttachedDevices, 0, ATTACHED_DEVICES_SIZE);
    comMsg->msgData = HID_CHANGE_MSG;
    checkRet = IOS_IoctlAsync(HIDHandle, GetDeviceChange, NULL, 0, AttachedDevices, ATTACHED_DEVICES_SIZE, ipcCallBack, comMsg);
    //hidchange = 1;
    #ifdef DISP_DEBUG
//    sprintf(txtbuffer, "GetDeviceChange %08x\r\n", checkRet);
//    writeLogFile(txtbuffer);
    #endif // DISP_DEBUG

    hidRun = 1;
    HID_Timer = gettime();
    LWP_CreateThread(&HID_Thread, HIDRun, NULL, NULL, 0, 70);

    // clear all hid buffer
    memset((void*)HID_BUF_LO, 0, HID_BUF_SIZE);

    usleep(100);
    #ifdef DISP_DEBUG
//    sprintf(txtbuffer, "HIDInit end\r\n");
//    writeLogFile(txtbuffer);
    #endif // DISP_DEBUG
}

/*
 * Controller configuration (see HIDConfig.h)
 * ------------------------------------------
 * Same order as Nintendont: an ini file on SD/USB first, then the built-in
 * table, so known controllers work with no files at all.
 */

// How long to wait for the main thread to read the ini file before using
// the built-in configuration instead.
#define HID_CFG_REQUEST_TIMEOUT_US   (5 * 1000 * 1000)

u32 hidControllerVID = 0;
u32 hidControllerPID = 0;
u32 hidControllerCfgSource = HID_CFG_SOURCE_NONE;

static void HIDSetRumbleData(const hidRumbleConfig *r)
{
    u32 DataAligned = (r->DataLen + 31) & (~31);

    // Sizes differ between devices: always reallocate.
    if (RawRumbleDataOn != NULL) iosFree(hId, RawRumbleDataOn);
    if (RawRumbleDataOff != NULL) iosFree(hId, RawRumbleDataOff);
    RawRumbleDataOn = (u8*)iosAlloc(hId, DataAligned);
    RawRumbleDataOff = (u8*)iosAlloc(hId, DataAligned);
    if (RawRumbleDataOn == NULL || RawRumbleDataOff == NULL)
    {
        if (RawRumbleDataOn != NULL) iosFree(hId, RawRumbleDataOn);
        if (RawRumbleDataOff != NULL) iosFree(hId, RawRumbleDataOff);
        RawRumbleDataOn = RawRumbleDataOff = NULL;
        return;
    }
    memset(RawRumbleDataOn, 0, DataAligned);
    memset(RawRumbleDataOff, 0, DataAligned);
    memcpy(RawRumbleDataOn, r->On, r->DataLen);
    memcpy(RawRumbleDataOff, r->Off, r->DataLen);
    DCFlushRange(RawRumbleDataOn, DataAligned);
    DCFlushRange(RawRumbleDataOff, DataAligned);

    RawRumbleDataLen = r->DataLen;
    RumbleType = r->Type;
    RumbleTransfers = r->Transfers;
    RumbleTransferLen = r->TransferLen;
    RumbleEnabled = 1;
}

// Ask the main thread (HIDUpdateControllerIni) to read the ini file.
// The HID thread must not touch the file system itself: the emulator reads
// discs and memory cards from the same devices on the main thread.
// Returns a malloc'ed, null terminated copy of the file, or NULL.
static char *HIDRequestConfigFile(u32 DeviceVID, u32 DevicePID, int CanTimeout)
{
    char *Data = NULL;
    u64 start = gettime();

    dbgprintf("Sending controller.ini request\r\n");
    memset((void*)HID_STATUS, 0, 0x20);
    *((vu32*)(HID_CFG_SIZE)) = DevicePID;
    *((vu32*)(HID_CHANGE)) = DeviceVID;     // request flag: written last
    HID_CTRL->VID = DeviceVID;

    loadingControllerIni = 1;
    while (hidRun)
    {
        if (*((vu32*)(HID_CHANGE)) == 0)
            break;
        if (CanTimeout && diff_usec(start, gettime()) > HID_CFG_REQUEST_TIMEOUT_US)
        {
            // Nobody answered (e.g. a game is loading): use the built-in config.
            *((vu32*)(HID_CHANGE)) = 0;
            *((vu32*)(HID_CFG_SIZE)) = 0;
            break;
        }
        usleep(1000);
    }
    loadingControllerIni = 0;

    u32 cfgsize = *((vu32*)(HID_CFG_SIZE));
    if (!hidRun || cfgsize == 0 || cfgsize >= HID_MEM2_CFG_FILE_MAX)
    {
        dbgprintf("HID:No controller config file found\r\n");
        return NULL;
    }

    Data = (char*)malloc(cfgsize + 1);
    if (Data != NULL)
    {
        memcpy(Data, (void*)HID_CFG_FILE, cfgsize);
        Data[cfgsize] = 0x00;    //null terminate the file
    }
    return Data;
}

static int HIDLoadControllerConfig(u32 DeviceVID, u32 DevicePID, u32 LoaderRequest)
{
    controller cfg;
    hidRumbleConfig rumble;
    int hasBuiltin = HIDConfigGetBuiltin(DeviceVID, DevicePID, NULL, NULL);
    int loaded = 0;

    RumbleEnabled = (DeviceVID == 0x054c && DevicePID == 0x0268);   // DS3 rumble is built in
    hidControllerCfgSource = HID_CFG_SOURCE_NONE;

    if (LoaderRequest)
    {
        // Without a built-in fallback, wait as long as it takes.
        char *Data = HIDRequestConfigFile(DeviceVID, DevicePID, hasBuiltin);
        if (Data != NULL)
        {
            loaded = HIDConfigParse(Data, DeviceVID, DevicePID, &cfg, &rumble);
            free(Data);
            if (loaded)
            {
                hidControllerCfgSource = HID_CFG_SOURCE_FILE;
                dbgprintf("HID:Config file for VID:%04X PID:%04X loaded\r\n", DeviceVID, DevicePID);
            }
        }
    }

    if (!loaded && hasBuiltin)
    {
        loaded = HIDConfigGetBuiltin(DeviceVID, DevicePID, &cfg, &rumble);
        hidControllerCfgSource = HID_CFG_SOURCE_BUILTIN;
        dbgprintf("HID:Using internal settings for VID:%04X PID:%04X\r\n", DeviceVID, DevicePID);
    }

    if (!loaded)
    {
        HID_CTRL->VID = 0;
        return 0;
    }

    memcpy(HID_CTRL, &cfg, sizeof(cfg));
    DCFlushRange(HID_CTRL, sizeof(cfg));
    if (rumble.Enabled)
        HIDSetRumbleData(&rumble);
    return 1;
}

static s32 HIDOpen( u32 LoaderRequest )
{
    s32 ret = -1;
    dbgprintf("HIDOpen()\r\n");

    memset((void*)HID_STATUS, 0, 0x20);
    u32 HIDControllerConnected = 0, HIDKeyboardConnected = 0;
    hidControllerConnected = 0;
    hidControllerVID = 0;
    hidControllerPID = 0;

    s32 *io_buffer = (s32*)iosAlloc(hId, 32);
    u8 *HIDHeap = (u8*)iosAlloc(hId, 0x60);
    u32 i;
    s32 chkRet;
    u32 DeviceVID = 0, DevicePID = 0;
    for (i = 0; i < 32; ++i)
    {
        if(AttachedDevices[i].vid != 0)
        {
            #ifdef DISP_DEBUG
//            sprintf(txtbuffer, "Device VID %05x PID %05x\r\n", AttachedDevices[i].vid, AttachedDevices[i].pid);
//            writeLogFile(txtbuffer);
//            DEBUG_print(txtbuffer, DBG_CORE3);
            #endif // DISP_DEBUG
            u32 DeviceID = AttachedDevices[i].device_id;
            if(DeviceID == ControllerID)
            {
                HIDControllerConnected = 1;
                hidControllerConnected = 1;
                hidControllerVID = AttachedDevices[i].vid;
                hidControllerPID = AttachedDevices[i].pid;
                continue;
            }
//            if(DeviceID == KeyboardID)
//            {
//                HIDKeyboardConnected = 1;
//                continue;
//            }
            DeviceVID = AttachedDevices[i].vid;
            DevicePID = AttachedDevices[i].pid;

            dbgprintf("HID:DeviceID:%u\r\n", DeviceID );
            dbgprintf("HID:VID:%04X PID:%04X\r\n", DeviceVID, DevicePID );

            memset(io_buffer, 0, 0x20);
            io_buffer[0] = DeviceID;
            io_buffer[2] = 1; //resume device
            chkRet = IOS_Ioctl(HIDHandle, ResumeDevice, io_buffer, 0x20, NULL, 0);
            #ifdef DISP_DEBUG
//            sprintf(txtbuffer, "ResumeDevice %05x\r\n", chkRet);
//            writeLogFile(txtbuffer);
            #endif // DISP_DEBUG

            memset(HIDHeap, 0, 0x60);

            memset(io_buffer, 0, 0x20);
            io_buffer[0] = DeviceID;
            io_buffer[2] = 0;
            chkRet = IOS_Ioctl(HIDHandle, GetDeviceParameters, io_buffer, 0x20, HIDHeap, 0x60);
            #ifdef DISP_DEBUG
//            sprintf(txtbuffer, "GetDeviceParameters %05x\r\n", chkRet);
//            writeLogFile(txtbuffer);
            #endif // DISP_DEBUG

            u32 Offset = 36;

            u32 DeviceDescLength    = *(vu8*)(HIDHeap+Offset);
            Offset += (DeviceDescLength+3)&(~3);

            u32 ConfigurationLength = *(vu8*)(HIDHeap+Offset);
            Offset += (ConfigurationLength+3)&(~3);

            u32 InterfaceDescLength = *(vu8*)(HIDHeap+Offset);

            u32 bInterfaceClass = *(vu8*)(HIDHeap+Offset+5);
            u32 bInterfaceSubClass = *(vu8*)(HIDHeap+Offset+6);
            u32 bInterfaceProtocol = *(vu8*)(HIDHeap+Offset+7);
            dbgprintf("HID:bInterfaceClass:%02X\r\n", bInterfaceClass );
            dbgprintf("HID:bInterfaceSubClass:%02X\r\n", bInterfaceSubClass );
            dbgprintf("HID:bInterfaceProtocol:%02X\r\n", bInterfaceProtocol );

            Offset += (InterfaceDescLength+3)&(~3);

            u32 EndpointDescLengthO = *(vu8*)(HIDHeap+Offset);

            u32 bEndpointAddress = *(vu8*)(HIDHeap+Offset+2);

            if( (bEndpointAddress & 0xF0) != 0x80 )
            {
                bEndpointAddressOut = bEndpointAddress;
                Offset += (EndpointDescLengthO+3)&(~3);
            }
            bEndpointAddress = *(vu8*)(HIDHeap+Offset+2);
            wMaxPacketSize   = *(vu16*)(HIDHeap+Offset+4);

            dbgprintf("HID:bEndpointAddress:%02X\r\n", bEndpointAddress );
            dbgprintf("HID:wMaxPacketSize  :%u\r\n", wMaxPacketSize );

            #ifdef DISP_DEBUG
//            sprintf(txtbuffer, "Chk %04x %04x %04x\r\n", bInterfaceClass, bInterfaceSubClass, bInterfaceProtocol);
//            writeLogFile(txtbuffer);
            #endif // DISP_DEBUG

//            if(!HIDKeyboardConnected &&
//                (bInterfaceClass == USB_CLASS_HID) &&
//                (bInterfaceSubClass == USB_SUBCLASS_BOOT) &&
//                (bInterfaceProtocol == USB_PROTOCOL_KEYBOARD))
//            {
//                dbgprintf("HID:Keyboard detected\r\n");
//                KeyboardID = DeviceID;
//                bEndpointAddressKeyboard = bEndpointAddress;
//                #ifdef DISP_DEBUG
////                sprintf(txtbuffer, "HIDKeyboardConnected %08x\r\n", bEndpointAddress);
////                writeLogFile(txtbuffer);
//                #endif // DISP_DEBUG
//                HIDKeyboardConnected = 1;
//                //set to boot protocol (0)
//                chkRet = HIDControlMessage(1, NULL, 0, USB_REQTYPE_INTERFACE_SET, USB_REQ_SETPROTOCOL, 0, 0);
//                #ifdef DISP_DEBUG
////                sprintf(txtbuffer, "HIDKeyboard CTRL MSG %08x\r\n", chkRet);
////                writeLogFile(txtbuffer);
//                #endif // DISP_DEBUG
//                //start reading data
//                HIDInterruptMessage(1, kbbuf, 8, bEndpointAddressKeyboard, READ_KEYBOARD_MSG);
//                //keyboardread = 1;
//                if(HIDControllerConnected)
//                    break;
//            }
//            else
            if(!HIDControllerConnected &&
                (bInterfaceProtocol != USB_PROTOCOL_KEYBOARD) &&
                (bInterfaceProtocol != USB_PROTOCOL_MOUSE))
            {
                #ifdef DISP_DEBUG
//                sprintf(txtbuffer, "HIDControllerConnected \r\n");
//                writeLogFile(txtbuffer);
                #endif // DISP_DEBUG

                memset(ps3buf, 0, 64);
                memcpy(ps3buf, rawData, sizeof(rawData));
                DCFlushRange((void*)ps3buf, 64);

                memset(gcbuf, 0, 32);
                gcbuf[0] = 0x13;

                HIDRead = NULL;
                HIDRumble = NULL;

                RumbleEnabled = 0;

                ControllerID = DeviceID;
                bEndpointAddressController = bEndpointAddress;

                if ( DeviceVID == 0x054c && DevicePID == 0x0268 )
                {
                    dbgprintf("HID:PS3 Dualshock Controller detected\r\n");
                    MemPacketSize = SS_DATA_LEN;
                    HIDPS3Init();
                    RumbleEnabled = 1;
                    HIDPS3SetRumble( 0, 0, 0, 0 );
                }
                else if ( DeviceVID == 0x057e && DevicePID == 0x0337 )
                {
                    HIDGCInit();
                }
                else if( DeviceVID == 0x054C && (DevicePID == 0x09CC || DevicePID == 0x05C4) )
                {
                    HIDPS4Init();
                }

                // Load the controller configuration, the way Nintendont does:
                // 1. an ini file on SD/USB (WiiStation or Nintendont format)
                // 2. the built-in table (HID_controllers.h)
                if (!HIDLoadControllerConfig(DeviceVID, DevicePID, LoaderRequest))
                {
                    dbgprintf("HID:No config for VID:%04X PID:%04X\r\n", DeviceVID, DevicePID);
                    continue;
                }

                if( HID_CTRL->Polltype == 0 )
                    MemPacketSize = 128;
                else if( HID_CTRL->MultiIn == 4 )    // up to 4 packets merged on 32 byte boundaries
                    MemPacketSize = (wMaxPacketSize > 128) ? wMaxPacketSize : 128;
                else
                    MemPacketSize = wMaxPacketSize;

                // The packet size can change from one device to the next.
                if (Packet != NULL) iosFree(hId, Packet);
                Packet = (u8*)iosAlloc(hId, (MemPacketSize + 31) & ~31);
                if (Packet == NULL)
                    continue;
                memset(Packet, 0, MemPacketSize);

                memset(HID_Packet, 0, MemPacketSize);
                DCFlushRange(HID_Packet, MemPacketSize);    // HidFormatData() invalidates these cache lines

                bool Polltype = HID_CTRL->Polltype;
                if(HID_CTRL->Polltype)
                    HIDRead = HIDIRQRead;
                else
                    HIDRead = HIDPS3Read;

                if((HID_CTRL->VID == 0x057E) && (HID_CTRL->PID == 0x0337))
                {
                    HIDRumble = HIDGCRumble;
                    RumbleEnabled = true;
                }
                else if(RumbleEnabled)
                {
                    if(Polltype)
                    {
                        if(RumbleType)
                            HIDRumble = HIDIRQRumble;
                        else
                            HIDRumble = HIDCTRLRumble;
                    }
                    else
                        HIDRumble = HIDPS3Rumble;
                }

                hidControllerVID = DeviceVID;
                hidControllerPID = DevicePID;
                HIDControllerConnected = 1;
                hidControllerConnected = 1;
//                if (HIDKeyboardConnected)
//                    break;
            }
        }
    }

    iosFree(hId, io_buffer);
    iosFree(hId, HIDHeap);

    #ifdef DISP_DEBUG
    //sprintf(txtbuffer, "HIDOpen ConnInfo %d %d \r\n", HIDControllerConnected, HIDKeyboardConnected);
    //writeLogFile(txtbuffer);
    #endif // DISP_DEBUG
    hidread = 0;
    if( !HIDControllerConnected )
    {
        dbgprintf("HID:No controller connected!\r\n");
        ControllerID = 0;
    }
    else //(re)start reading
    {
        memset((void*)HID_STATUS, 0, 0x20);
        *((u32*)(HID_STATUS)) = 1;
        //sync_after_write((void*)HID_STATUS, 0x20);
        if(HID_CTRL->Polltype)
        {
            HIDInterruptMessage(0, Packet, wMaxPacketSize, bEndpointAddressController, READ_CONTROLLER_MSG);
            //hidread = 1;
        }
        else
        {
            HIDControlMessage(0, Packet, SS_DATA_LEN, USB_REQTYPE_INTERFACE_GET,
                USB_REQ_GETREPORT, (USB_REPTYPE_INPUT<<8) | 0x1, READ_CONTROLLER_MSG);
            //hidread = 1;
        }
    }

//    keyboardread = 0;
//    if ( !HIDKeyboardConnected )
//    {
//        dbgprintf("HID:No keyboard connected!\r\n");
//        KeyboardID = 0;
//        memset(kb_input, 0, 8);
//    }
//    else {
//        //(re)start reading
//        HIDInterruptMessage(1, kbbuf, 8, bEndpointAddressKeyboard, READ_KEYBOARD_MSG);
//        //keyboardread = 1;
//    }

    return 0;
}

void HIDClose(int closeType)
{
    if (closeType == 0)
    {
        hidRun = 0;
        hidchange = 0;
        hidattach = 0;
        hidattached = 0;
    }
    else
    {
        usleep(300);

        if (HID_Thread != LWP_THREAD_NULL)
        {
            LWP_JoinThread(HID_Thread, NULL);
            HID_Thread = LWP_THREAD_NULL;
        }

        if (HIDHandle)
        {
            IOS_Close(HIDHandle);
            HIDHandle = -1;
        }

        if (ps3buf != NULL) iosFree(hId, ps3buf);
        if (gcbuf != NULL) iosFree(hId, gcbuf);
        if (kbbuf != NULL) iosFree(hId, kbbuf);

        if (read_ctrl_req != NULL) iosFree(hId, read_ctrl_req);
        if (write_ctrl_req != NULL) iosFree(hId, write_ctrl_req);
        if (read_irq_req != NULL) iosFree(hId, read_irq_req);
        if (write_irq_req != NULL) iosFree(hId, write_irq_req);
        if (read_kb_ctrl_req != NULL) iosFree(hId, read_kb_ctrl_req);
        if (write_kb_ctrl_req != NULL) iosFree(hId, write_kb_ctrl_req);
        if (read_kb_irq_req != NULL) iosFree(hId, read_kb_irq_req);
        if (write_kb_irq_req != NULL) iosFree(hId, write_kb_irq_req);
        if (comMsg != NULL) iosFree(hId, comMsg);

        if (AttachedDevices != NULL) iosFree(hId, AttachedDevices);
        if (Packet != NULL) iosFree(hId, Packet);
        if (RawRumbleDataOn != NULL) iosFree(hId, RawRumbleDataOn);
        if (RawRumbleDataOff != NULL) iosFree(hId, RawRumbleDataOff);
    }
}

int IsHidRuning(void)
{
    return hidRun;
}

static u32 *HIDRun(void *param)
{
    while (hidRun)
    {
        extern char shutdown;
        if (shutdown)
        {
            break;
        }
        HIDUpdateRegisters(1);
        usleep(800);
    }
    return 0;
}

static s32 HIDControlMessage(u32 isKBreq, u8 *Data, u32 Length, u32 RequestType, u32 Request, u32 Value, s32 msgData)
{
    u8 request_dir = !!(RequestType & USB_CTRLTYPE_DIR_DEVICE2HOST);
    struct _usb_msg *msg;

    if(isKBreq)
    {
        msg = request_dir ? read_kb_ctrl_req : write_kb_ctrl_req;
        msg->fd = KeyboardID;
    }
    else
    {
        msg = request_dir ? read_ctrl_req : write_ctrl_req;
        msg->fd = ControllerID;
    }

    msg->ctrl.bmRequestType = RequestType;
    msg->ctrl.bmRequest = Request;
    msg->ctrl.wValue = Value;
    msg->ctrl.wIndex = 0;
    msg->ctrl.wLength = Length;
    msg->ctrl.rpData = Data;

    msg->vec[0].data = msg;
    msg->vec[0].len = 64;
    msg->vec[1].data = Data;
    msg->vec[1].len = Length;

    s32 ret;
    if (msgData != 0)
    {
        msg->msgData = msgData;
        ret = IOS_IoctlvAsync(HIDHandle, ControlMessage, 2-request_dir, request_dir, msg->vec, ipcCallBack, msg);
    }
    else
    {
        ret = IOS_Ioctlv(HIDHandle, ControlMessage, 2-request_dir, request_dir, msg->vec);
    }

    return ret;
}

static s32 HIDInterruptMessage(u32 isKBreq, u8 *Data, u32 Length, u32 Endpoint, s32 msgData)
{
    u8 endpoint_dir = !!(Endpoint & USB_ENDPOINT_IN);
    struct _usb_msg *msg;

    if(isKBreq)
    {
        msg = endpoint_dir ? read_kb_irq_req : write_kb_irq_req;
        msg->fd = KeyboardID;
    }
    else
    {
        msg = endpoint_dir ? read_irq_req : write_irq_req;
        msg->fd = ControllerID;
    }
    msg->hid_intr_dir = !endpoint_dir;

    msg->vec[0].data = msg;
    msg->vec[0].len = 64;
    msg->vec[1].data = Data;
    msg->vec[1].len = Length;

    s32 ret;
    if (msgData != 0)
    {
        msg->msgData = msgData;
        ret = IOS_IoctlvAsync(HIDHandle, InterruptMessage, 2-endpoint_dir, endpoint_dir, msg->vec, ipcCallBack, msg);
    }
    else
    {
        ret = IOS_Ioctlv(HIDHandle, InterruptMessage, 2-endpoint_dir, endpoint_dir, msg->vec);
    }

    return ret;
}

static void HIDGCInit()
{
    s32 ret = HIDInterruptMessage(0, gcbuf, 1, bEndpointAddressOut, 0);
    if( ret < 0 )
    {
        #ifdef DISP_DEBUG
//        sprintf(txtbuffer, "HIDGCInit error %08x\r\n", ret);
//        writeLogFile(txtbuffer);
        #endif // DISP_DEBUG
    }
}

static void HIDPS3Init()
{
    u8 *buf = (u8*)iosAlloc(hId, 32);
    memset( buf, 0, 0x20 );
    s32 ret = HIDControlMessage(0, buf, 17, USB_REQTYPE_INTERFACE_GET,
            USB_REQ_GETREPORT, (USB_REPTYPE_FEATURE<<8) | 0xf2, 0);
    if( ret < 0 )
    {
        #ifdef DISP_DEBUG
//        sprintf(txtbuffer, "HIDPS3Init error %08x\r\n", ret);
//        writeLogFile(txtbuffer);
        #endif // DISP_DEBUG
    }
    iosFree(hId, buf);
}

static void HIDPS4Init()
{
    static u8 ps4Buf[] ATTRIBUTE_ALIGN(32) = {
        0x05, // Report ID
        0x03, 0x00, 0x00,
        0, // Fast motor
        0, // Slow motor
        0, 0, 32, // RGB
        0x00, // LED on duration
        0x00  // LED off duration
    };
    u8 *buf = (u8*)iosAlloc(hId, 32);
    memset( buf, 0, 0x20 );
    memcpy(buf, ps4Buf, sizeof(ps4Buf));

    HIDInterruptMessage(0, buf, sizeof(ps4Buf), bEndpointAddressController, HID_SET_LEDS);

    iosFree(hId, buf);
}

static void HIDPS3SetLED( u8 led )
{
    ps3buf[10] = ss_led_pattern[led];
    DCFlushRange((void*)ps3buf, 64);

    s32 ret = HIDInterruptMessage(0, ps3buf, sizeof(rawData), 0x02, 0);
    if( ret < 0 )
        dbgprintf("ES:IOS_Ioctl():%d\r\n", ret );
}

static void HIDPS3SetRumble( u8 duration_right, u8 power_right, u8 duration_left, u8 power_left)
{
    #ifdef DISP_DEBUG
    sprintf(txtbuffer, "PS3Rumble %d %d %d %d\r\n", duration_right, power_right, duration_left, power_left);
    DEBUG_print(txtbuffer, DBG_GPU3);
    #endif // DISP_DEBUG
    //ps3buf[2] = duration_right;
    ps3buf[3] = power_right;
    //ps3buf[4] = duration_left;
    ps3buf[5] = power_left;
    DCFlushRange((void*)ps3buf, 64);

    s32 ret = HIDInterruptMessage(0, ps3buf, sizeof(rawData), 0x02, HID_SET_RUMBLE);
}

static vu32 HIDRumbleCurrent = 0, HIDRumbleLast = 0;

static void HIDPS3Read()
{
    if( !PS3LedSet && Packet[4] )
    {
        HIDPS3SetLED(1);
        PS3LedSet = 1;
    }

    memcpy(HID_Packet, Packet, SS_DATA_LEN);
    DCFlushRange((void*)HID_Packet, SS_DATA_LEN);

    HIDControlMessage(0, Packet, SS_DATA_LEN, USB_REQTYPE_INTERFACE_GET,
            USB_REQ_GETREPORT, (USB_REPTYPE_INPUT<<8) | 0x1, READ_CONTROLLER_MSG);
    //hidread = 1;
}

static void HIDGCRumble(u32 input)
{
    #ifdef DISP_DEBUG
    sprintf(txtbuffer, "HIDGCRumble %08x\r\n", input);
    DEBUG_print(txtbuffer, DBG_GPU3);
    #endif // DISP_DEBUG
    gcbuf[0] = 0x11;
    gcbuf[1] = input & 1;
    gcbuf[2] = (input >> 1) & 1;
    gcbuf[3] = (input >> 2) & 1;
    gcbuf[4] = (input >> 3) & 1;
    DCFlushRange((void*)gcbuf, 32);

    HIDInterruptMessage(0, gcbuf, 5, bEndpointAddressOut, HID_SET_RUMBLE);
}

static void HIDIRQRumble(u32 Enable)
{
    #ifdef DISP_DEBUG
    sprintf(txtbuffer, "HIDIRQRumble %d\r\n", Enable);
    DEBUG_print(txtbuffer, DBG_GPU3);
    #endif // DISP_DEBUG
    u8 *buf = (Enable) ? RawRumbleDataOn : RawRumbleDataOff;
    u32 i = 0;
irqrumblerepeat:
    HIDInterruptMessage(0, buf, RumbleTransferLen, bEndpointAddressOut, HID_SET_RUMBLE);
    i++;
    if(i < RumbleTransfers)
    {
        buf += RumbleTransferLen;
        goto irqrumblerepeat;
    }
}

static void HIDCTRLRumble(u32 Enable)
{
    #ifdef DISP_DEBUG
    sprintf(txtbuffer, "HIDCTRLRumble %d\r\n", Enable);
    DEBUG_print(txtbuffer, DBG_GPU3);
    #endif // DISP_DEBUG
    u8 *buf = (Enable) ? RawRumbleDataOn : RawRumbleDataOff;
    u32 i = 0;
ctrlrumblerepeat:
    i++;
    HIDControlMessage(0, buf, RumbleTransferLen, USB_REQTYPE_INTERFACE_SET,
            USB_REQ_SETREPORT, (USB_REPTYPE_OUTPUT<<8) | 0x1, HID_SET_RUMBLE);
    if(i < RumbleTransfers)
    {
        buf += RumbleTransferLen;
        goto ctrlrumblerepeat;
    }
}

static void HIDIRQRead()
{
    u8 controllerNumber;

    switch( HID_CTRL->MultiIn )
    {
        case 4: // multiple controllers from a single adapter, one packet per controller (e.g. PSX/PS2 splitters).
                // The first byte is the controller number, starting at 1. MultiInValue is the number of pads (1-4).
                // Packets are merged into HID_Packet on 32 byte boundaries (same as Nintendont).
            controllerNumber = Packet[0];
            if ((controllerNumber < 1) || (controllerNumber > HID_CTRL->MultiInValue) || (controllerNumber > NIN_CFG_MAXPAD))
                goto dohidirqread;
            memcpy((u8*)HID_Packet + (32 * (controllerNumber - 1)), Packet, (wMaxPacketSize > 32) ? 32 : wMaxPacketSize);
            DCFlushRange((u8*)HID_Packet + (32 * (controllerNumber - 1)), 32);
            goto dohidirqread;
        default:
        case 0:    // MultiIn disabled
        case 3: // multiple controllers from a single adapter all controllers in 1 message
            break;
        case 1:    // match single controller filter on the first byte
            if (Packet[0] != HID_CTRL->MultiInValue)
                goto dohidirqread;
            break;
        case 2: // multiple controllers from a single adapter first byte contains controller number
            if ((Packet[0] < HID_CTRL->MultiInValue) || (Packet[0] > NIN_CFG_MAXPAD))
                goto dohidirqread;
            break;
    }
    memcpy(HID_Packet, Packet, wMaxPacketSize);
    DCFlushRange((void*)HID_Packet, wMaxPacketSize);
    #ifdef DISP_DEBUG
    //sprintf(txtbuffer, "HIDIRQRead %08x %08x %08x %08x \r\n", *(u32*)HID_Packet, *((u32*)HID_Packet + 1), *((u32*)HID_Packet + 2), *((u32*)HID_Packet + 3));
    //DEBUG_print(txtbuffer, DBG_GPU3);
    #endif // DISP_DEBUG
dohidirqread:
    HIDInterruptMessage(0, Packet, wMaxPacketSize, bEndpointAddressController, READ_CONTROLLER_MSG);
    //hidread = 1;
}

static void HIDPS3Rumble( u32 rumblePower )
{
    if (rumblePower)
    {
        HIDPS3SetRumble( 0xFF, 0, 0, 0xFF );
    }
    else
    {
        HIDPS3SetRumble( 0, 0, 0, 0 );
    }
}

//static void KeyboardRead()
//{
//    memcpy(kb_input, kbbuf, 8);
//    HIDInterruptMessage(1, kbbuf, 8, bEndpointAddressKeyboard, READ_KEYBOARD_MSG);
//}

static void HIDUpdateRegisters(u32 LoaderRequest)
{
    //u32 nextTimer = gettime();
    if (diff_usec(HID_Timer, gettime()) > 2500) // about 50 times a second
    {
        if (hidchange == 1)
        {
            hidattached = 0;
            //wait half a second for devices to
            //actually attach properly
            if (hidwaittimer < 60)
                hidwaittimer++;
            else
            {
                #ifdef DISP_DEBUG
//                sprintf(txtbuffer, "AttachFinish\r\n");
//                writeLogFile(txtbuffer);
                #endif // DISP_DEBUG
                hidchange = 0;
                hidwaittimer = 0;
                //If you dont do that it wont update anymore
                comMsg->msgData = HID_ATTACH_MSG;
                IOS_IoctlAsync(HIDHandle, AttachFinish, NULL, 0, NULL, 0, ipcCallBack, comMsg);
                //hidattach = 1;
            }
        }
        if (hidattach == 1)
        {
            hidattach = 0;
            hidattached = 1;
            HIDOpen(LoaderRequest);
            comMsg->msgData = HID_CHANGE_MSG;
            u32 checkRet = IOS_IoctlAsync(HIDHandle, GetDeviceChange, NULL, 0, AttachedDevices, ATTACHED_DEVICES_SIZE, ipcCallBack, comMsg);
            #ifdef DISP_DEBUG
//            sprintf(txtbuffer, "GetDeviceChange %08x\r\n", checkRet);
//            writeLogFile(txtbuffer);
            #endif // DISP_DEBUG
            //hidchange = 1;
        }
        if (hidattached)
        {
            if(RumbleEnabled)
            {
                HIDRumbleCurrent = *((u32*)(MotorCommand));
                if( HIDRumbleLast != HIDRumbleCurrent )
                {
                    if(HIDRumble) HIDRumble( HIDRumbleCurrent );
                    HIDRumbleLast = HIDRumbleCurrent;
                }
            }

            if (hidread == 1)
            {
                hidread = 0;
                if(HIDRead) HIDRead();
            }
//            if(keyboardread == 1)
//            {
//                keyboardread = 0;
//                KeyboardRead();
//            }
        }
        HID_Timer = gettime();
    }
}

// Functions for synchronously reading data
// However, due to its impact on overall efficiency, it will not be used temporarily
void HIDReadData(void)
{
    if (hidattached)
    {
        if(hidread == 1)
        {
            hidread = 0;
            if(HIDRead) HIDRead();
        }
//        if(keyboardread == 1)
//        {
//            keyboardread = 0;
//            KeyboardRead();
//        }
        if (RumbleEnabled)
        {
            HIDRumbleCurrent = *((u32*)(MotorCommand));
            if( HIDRumbleLast != HIDRumbleCurrent )
            {
                if(HIDRumble) HIDRumble( HIDRumbleCurrent );
                HIDRumbleLast = HIDRumbleCurrent;
            }
        }
    }
}
