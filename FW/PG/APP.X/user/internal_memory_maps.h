#ifndef INTERNAL_MEMORY_MAPS_H
#define	INTERNAL_MEMORY_MAPS_H

#include "common/libdef.h"
#include "system/system.h"

#define SRAM_BEGIN_ADDR     0x806000U
#define SRAM_END_ADDR       0x807FFFU
#define SRAM_SIZE           0x2000U

#define BOOT_BEGIN_ADDR     ((uint32_t) FLASHSTART)
#define BOOT_PAGE_COUNT     0x1EUL // FUSE.BOOTSIZE in configure bits
#define BOOT_END_ADDR       ((BOOT_PAGE_COUNT*(uint32_t) PROGMEM_PAGE_SIZE)+BOOT_BEGIN_ADDR-1)

#define APPCODE_BEGIN_ADDR  (BOOT_END_ADDR+1UL)
#define APPCODE_PAGE_COUNT  (128UL-BOOT_PAGE_COUNT)//0x62UL // FUSE.CODESIZE in configure bits
#define APPCODE_END_ADDR    ((APPCODE_PAGE_COUNT*(uint32_t) PROGMEM_PAGE_SIZE)+APPCODE_BEGIN_ADDR-1)

#if(APPCODE_PAGE_COUNT>0)
#define APPDATA_BEGIN_ADDR  (APPCODE_END_ADDR+1UL)
#define APPDATA_PAGE_COUNT  0x0UL
#define APPDATA_END_ADDR    ((uint32_t) FLASHEND)
#endif

#define MAGIC_START_KEY     0x55AA
#define MAGIC_STOP_KEY      0xAA55
#define MAGIC_EXCEPT_KEY    0x5A5A
#define BOOT_KEY            0xA5A5

typedef struct {
    uint32_t BEGIN_ADDR;
    uint32_t PAGE_COUNT;
    uint32_t END_ADDR;
} __attribute_packed__ inter_memmap_t;

typedef struct {
    uint16_t Start;
    uint32_t RtccTs;
    uint16_t Boot;
    uint16_t Except;
    uint16_t Stop;
} __attribute_packed__ noinit_t;

noinit_t *NoInitMem(void);
const inter_memmap_t *BootMem(void); // return boot memory info
const inter_memmap_t *AppCodeMem(void); // return appcode memory info
const inter_memmap_t *AppDataMem(void); // return appdata memory info
const inter_memmap_t *EepromMem(void); // return eeprom memory info

void Display_InterMemMap(void);

static inline void MagicKey_Update(void)
{
    NoInitMem()->Start=MAGIC_START_KEY;
    NoInitMem()->Stop=MAGIC_STOP_KEY;
}

#endif
