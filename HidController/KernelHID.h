#ifndef __HID_H__
#define __HID_H__

#ifdef __cplusplus
extern "C" {
#endif

#include "global.h"
#include "PS3Controller.h"
#include "HIDConfig.h"
#include "../Gamecube/MEM2.h"

#define C_NOT_SET	(0<<0)
//#define HID_CTRL_ADDR                    0x93005000
//#define HID_Packet_ADDR                  0x93005100

/////////////////////////////

#define HID_MEM2_WIIU_MOTOR_CMD          (HID_BUF_LO + 0x10)   // MotorCommand 0x93003010
#define HID_MEM2_MOTOR_CMD               (HID_BUF_LO + 0x20)   // MotorCommand 0x93003020
#define HID_MEM2_PAD_USED                (HID_BUF_LO + 0x24)   // PadUsed      0x93003024
#define HID_MEM2_PAD_BUFF                (HID_BUF_LO + 0x100)  // PadBuff      0x93003100

#define HID_MEM2_PAD_IS_BARREL           (HID_BUF_LO + 0x130)  // PADIsBarrel      0x93003130
#define HID_MEM2_PAD_BARREL_ENABLED      (HID_BUF_LO + 0x140)  // PADBarrelEnabled 0x93003140
#define HID_MEM2_PAD_BARREL_PRESS        (HID_BUF_LO + 0x150)  // PADBarrelPress   0x93003150

#define HID_MEM2_STATUS                  (HID_BUF_LO + 0x440)  // HID_STATUS      0x93003440
#define HID_MEM2_CHANGE                  (HID_BUF_LO + 0x444)  // HID_CHANGE      0x93003444
#define HID_MEM2_CFG_SIZE                (HID_BUF_LO + 0x448)  // HID_CFG_SIZE    0x93003448

#define HID_MEM2_CTRL_ADDR               (HID_BUF_LO + 0x600)  // HID_CTRL_ADDR   0x93005000
#define HID_MEM2_PACKET_ADDR             (HID_BUF_LO + 0x700)  // HID_Packet_ADDR 0x93005100

// Controller ini file handed from the main thread to the HID thread.
// It used to sit at +0x460, where anything longer than 416 bytes ran over
// HID_CTRL and HID_Packet. It now has its own 32KB window.
#define HID_MEM2_CFG_FILE                (HID_BUF_LO + 0x1000)
#define HID_MEM2_CFG_FILE_MAX            (0x8000)

// Where the configuration of the connected controller came from.
#define HID_CFG_SOURCE_NONE              0
#define HID_CFG_SOURCE_FILE              1  // ini file on SD/USB
#define HID_CFG_SOURCE_BUILTIN           2  // built-in table (HID_controllers.h)

///////////////////////////////

#define USB_REPTYPE_FEATURE                             0x03
#define USB_REPTYPE_OUTPUT                              0x02
#define USB_REPTYPE_INPUT                               0x01


#define USB_REQ_GETREPORT                               0x01
#define USB_REQ_GETDESCRIPTOR                           0x06
#define USB_REQ_SETREPORT                               0x09


/* control message request type bitmask */
#define USB_CTRLTYPE_DIR_HOST2DEVICE    (0<<7)
#define USB_CTRLTYPE_DIR_DEVICE2HOST    (1<<7)
#define USB_CTRLTYPE_TYPE_STANDARD              (0<<5)
#define USB_CTRLTYPE_TYPE_CLASS                 (1<<5)
#define USB_CTRLTYPE_TYPE_VENDOR                (2<<5)
#define USB_CTRLTYPE_TYPE_RESERVED              (3<<5)
#define USB_CTRLTYPE_REC_DEVICE                 0
#define USB_CTRLTYPE_REC_INTERFACE              1
#define USB_CTRLTYPE_REC_ENDPOINT               2
#define USB_CTRLTYPE_REC_OTHER                  3


#define USB_REQTYPE_INTERFACE_GET       (USB_CTRLTYPE_DIR_DEVICE2HOST|USB_CTRLTYPE_TYPE_CLASS|USB_CTRLTYPE_REC_INTERFACE)
#define USB_REQTYPE_INTERFACE_SET       (USB_CTRLTYPE_DIR_HOST2DEVICE|USB_CTRLTYPE_TYPE_CLASS|USB_CTRLTYPE_REC_INTERFACE)

typedef struct {
	u8 padding[16]; // anything you want can go here
	s32 device_no;
	union {
		struct {
			u8 bmRequestType;
			u8 bmRequest;
			u16 wValue;
			u16 wIndex;
			u16 wLength;
		} control;
		struct {
			u32 endpoint;
			u32 dLength;
		} interrupt;
		struct {
			u8 bIndex;
		} string;
	};
	void *data; // virtual pointer, not physical!
} req_args; // 32 bytes

void HIDInit(u32 ios);
void HIDClose(int closeType);


u32 HidFormatData(void);
void HIDUpdateControllerIni();

void HIDReadData(void);
int IsHidRuning(void);

// Number of PSX pads the connected HID device provides (1, or up to 4 for
// multi-port adapters such as the Wii U GameCube adapter).
u32 HIDGetPadCount(void);
// Bit mask of the pads that currently have a controller (bit 0 = pad 1).
u32 HIDGetPadsUsed(void);
// Per-pad rumble request (pad 0-3).
void HIDSetRumble(int pad, u32 rumble);

extern s32 hidControllerConnected;
extern s32 loadingControllerIni;
extern u32 hidControllerVID;
extern u32 hidControllerPID;
extern u32 hidControllerCfgSource;

#ifdef __cplusplus
}
#endif
#endif
