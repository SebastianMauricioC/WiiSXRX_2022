/***************************************************************************
 *   Copyright (C) 2024 WiiStation                                         *
 *                                                                         *
 *   This program is free software; you can redistribute it and/or modify  *
 *   it under the terms of the GNU General Public License as published by  *
 *   the Free Software Foundation; either version 2 of the License, or     *
 *   (at your option) any later version.                                   *
 ***************************************************************************/

/*
 * USB HID controller configuration: ini parser and built-in controller table.
 *
 * Like Nintendont, a controller works out of the box when it is in the
 * built-in table (HID_controllers.h). An ini file on SD/USB overrides it.
 *
 * Both ini dialects are accepted:
 *   WiiStation: KeyA/KeyB/KeyX/KeyY = Square/Cross/Circle/Triangle,
 *               KeyL1/KeyR1/KeyL2/KeyR2, KeyStart, KeySelect, KeyLeft...
 *   Nintendont: A/B/X/Y/Z/L/R/S, Left... (a GameCube pad). Its face buttons
 *               are mapped by position like a real GameCube pad in
 *               controller-GC.c: B=Square A=Cross X=Circle Y=Triangle,
 *               Z=R1 L=L2 R=R2 S=Start. L1/Select only come from KeyL1/KeySelect.
 * When a WiiStation key is present it wins, so a Nintendont file can be
 * completed with KeyL1= and KeySelect= lines.
 *
 * This file has no IOS/libogc dependencies so host_tests can build it.
 */

#ifndef __HID_CONFIG_H__
#define __HID_CONFIG_H__

#ifdef __cplusplus
extern "C" {
#endif

#ifdef HID_CONFIG_HOST_TEST
#include <stdint.h>
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int8_t s8;
#else
#include "global.h"
#endif

#define INI_KYY_A                    "KeyA"
#define INI_KYY_B                    "KeyB"
#define INI_KYY_X                    "KeyX"
#define INI_KYY_Y                    "KeyY"
#define INI_KYY_L1                   "KeyL1"
#define INI_KYY_L2                   "KeyL2"
#define INI_KYY_R1                   "KeyR1"
#define INI_KYY_R2                   "KeyR2"
#define INI_KYY_START                "KeyStart"
#define INI_KYY_SELECT               "KeySelect"
#define INI_KYY_LEFT                 "KeyLeft"
#define INI_KYY_DOWN                 "KeyDown"
#define INI_KYY_RIGHT                "KeyRight"
#define INI_KYY_UP                   "KeyUp"
#define INI_KYY_STICKX               "StickX"
#define INI_KYY_STICKY               "StickY"
#define INI_KYY_CSTICKX              "CStickX"
#define INI_KYY_CSTICKY              "CStickY"
#define INI_KYY_LANALOG              "LAnalog"
#define INI_KYY_RANALOG              "RAnalog"

#define INI_KYY_RIGHT_UP             "RightUp"
#define INI_KYY_DOWN_RIGHT           "DownRight"
#define INI_KYY_DOWN_LEFT            "DownLeft"
#define INI_KYY_UP_LEFT              "UpLeft"

#define INI_KYY_ZL                   "KeyZL"

#define INI_KYY_VID                  "VID"
#define INI_KYY_PID                  "PID"
#define INI_KYY_POLL_TYPE            "Polltype"
#define INI_KYY_DPAD                 "DPAD"
#define INI_KYY_DIGITAl_LR           "DigitalLR"
#define INI_KYY_MULTI_IN             "MultiIn"
#define INI_KYY_MULTI_IN_VAL         "MultiInValue"

#define INI_KYY_RUMBLE               "Rumble"
#define INI_KYY_RUMBLE_DATA_LEN      "RumbleDataLen"
#define INI_KYY_RUMBLE_DATA_ON       "RumbleDataOn"
#define INI_KYY_RUMBLE_DATA_OFF      "RumbleDataOff"
#define INI_KYY_RUMBLE_TYPE          "RumbleType"
#define INI_KYY_RUMBLE_TRANS_LEN     "RumbleTransferLen"
#define INI_KYY_RUMBLE_TRANS         "RumbleTransfers"

typedef struct Layout
{
	u32 Offset;
	u32 Mask;
} layout;

typedef struct StickLayout
{
	u32 	Offset;
	s8		DeadZone;
	u32		Radius;
} stickLayout;

typedef struct Controller
{
	u32 VID;
	u32 PID;
	u32 Polltype;
	u32 DPAD;
	u32 DPADMask;
	u32 DigitalLR;
	u32 MultiIn;
	u32 MultiInValue;

	layout Power;

	layout A;
	layout B;
	layout X;
	layout Y;
	layout ZL;
	layout Z;

	layout L;
	layout R;
	layout L1; // L1 for WiiStation
	layout R1; // R1 for WiiStation
	layout S;
	layout Select; // Select for WiiStation

	layout Left;
	layout Down;
	layout Right;
	layout Up;

	layout RightUp;
	layout DownRight;
	layout DownLeft;
	layout UpLeft;

	stickLayout StickX;
	stickLayout StickY;
	stickLayout CStickX;
	stickLayout CStickY;
	u32 LAnalog;
	u32 RAnalog;

} controller;

typedef struct Rumble {
	u32 VID;
	u32 PID;

	u32 RumbleType;
	u32 RumbleDataLen;
	u32 RumbleTransfers;
	u32 RumbleTransferLen;
	u8 *RumbleDataOn;
	u8 *RumbleDataOff;
} kernelRumble;

#define HID_RUMBLE_DATA_MAX  64

typedef struct
{
	u32 Enabled;
	u32 Type;           // 1 = interrupt transfer, 0 = control transfer
	u32 DataLen;
	u32 Transfers;
	u32 TransferLen;
	u8  On[HID_RUMBLE_DATA_MAX];
	u8  Off[HID_RUMBLE_DATA_MAX];
} hidRumbleConfig;

// Value of "<EntryName>=" at the start of a line, Index-th comma separated
// field, hexadecimal. 0 when absent.
u32 HIDConfigGetHex(const char *Data, const char *EntryName, u32 Index);

// Parse an ini file (either dialect). Returns 0 if it is not for this
// VID/PID or is invalid. rumble may be NULL.
int HIDConfigParse(const char *Data, u32 DeviceVID, u32 DevicePID, controller *out, hidRumbleConfig *rumble);

// Built-in table lookups. Return 0 when the device is not in the table.
int HIDConfigGetBuiltin(u32 DeviceVID, u32 DevicePID, controller *out, hidRumbleConfig *rumble);

// Number of entries in the built-in table (for tests).
u32 HIDConfigBuiltinCount(void);

#ifdef __cplusplus
}
#endif
#endif
