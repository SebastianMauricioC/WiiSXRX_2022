/****************************************************************************
 * Snes9x Nintendo Wii/Gamecube Port
 *
 * Tantric 2009-2010
 *
 * filelist.h
 *
 * Contains a list of all of the files stored in the images/, fonts/, and
 * sounds/ folders
 ***************************************************************************/

#ifndef _FILELIST_H_
#define _FILELIST_H_

#include <gccore.h>

// Languages
// Sizes come from the <name>_end symbol: newer bin2s no longer exports <name>_size.
extern const u8		jp_lang[];
extern const u8		jp_lang_end[];
#define jp_lang_size	((u32)(jp_lang_end - jp_lang))
extern const u8		en_lang[];
extern const u8		en_lang_end[];
#define en_lang_size	((u32)(en_lang_end - en_lang))
extern const u8		de_lang[];
extern const u8		de_lang_end[];
#define de_lang_size	((u32)(de_lang_end - de_lang))
extern const u8		fr_lang[];
extern const u8		fr_lang_end[];
#define fr_lang_size	((u32)(fr_lang_end - fr_lang))
extern const u8		es_lang[];
extern const u8		es_lang_end[];
#define es_lang_size	((u32)(es_lang_end - es_lang))
extern const u8		it_lang[];
extern const u8		it_lang_end[];
#define it_lang_size	((u32)(it_lang_end - it_lang))
extern const u8		nl_lang[];
extern const u8		nl_lang_end[];
#define nl_lang_size	((u32)(nl_lang_end - nl_lang))
extern const u8		zh_lang[];
extern const u8		zh_lang_end[];
#define zh_lang_size	((u32)(zh_lang_end - zh_lang))
extern const u8		kr_lang[];
extern const u8		kr_lang_end[];
#define kr_lang_size	((u32)(kr_lang_end - kr_lang))
extern const u8		pt_lang[];
extern const u8		pt_lang_end[];
#define pt_lang_size	((u32)(pt_lang_end - pt_lang))
extern const u8		pt_br_lang[];
extern const u8		pt_br_lang_end[];
#define pt_br_lang_size	((u32)(pt_br_lang_end - pt_br_lang))
extern const u8		ca_lang[];
extern const u8		ca_lang_end[];
#define ca_lang_size	((u32)(ca_lang_end - ca_lang))
extern const u8		tr_lang[];
extern const u8		tr_lang_end[];
#define tr_lang_size	((u32)(tr_lang_end - tr_lang))

#endif
