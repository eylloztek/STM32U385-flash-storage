#include "mainApp.h"



#define STM32U3_FLASH_BASE      0x08000000U
#define STM32U3_PAGE_SIZE       4096U       /* 4 KB per page on STM32U385 */

/* ── Sector / Page Size ─────────────────────────────────────────────────── */

uint32_t syn_port_flash_sector_size(uint32_t addr)
{
    (void)addr;
    return STM32U3_PAGE_SIZE; /* 4096 bytes */
}

/* ── Page Erase ─────────────────────────────────────────────────────────── */

SYN_Status syn_port_flash_erase(uint32_t addr)
{
    HAL_FLASH_Unlock();

    /* Clear any prior flash flags */
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

    uint32_t page_index = (addr - STM32U3_FLASH_BASE) / STM32U3_PAGE_SIZE;

    FLASH_EraseInitTypeDef erase_init;
    memset(&erase_init, 0, sizeof(erase_init));
    erase_init.TypeErase = FLASH_TYPEERASE_PAGES;
    erase_init.Banks     = FLASH_BANK_1;
    erase_init.Page      = page_index;
    erase_init.NbPages   = 1U;

    uint32_t page_error = 0U;
    HAL_StatusTypeDef status = HAL_FLASHEx_Erase(&erase_init, &page_error);

    HAL_FLASH_Lock();

    return (status == HAL_OK) ? SYN_OK : SYN_ERROR;
}

/* ── Doubleword (64-bit) Write with ECC ─────────────────────────────────── */

SYN_Status syn_port_flash_write(uint32_t addr, const void *buf, size_t len)
{
    if (buf == NULL) return SYN_INVALID_PARAM;
    if (len == 0U)   return SYN_OK;

    HAL_FLASH_Unlock();

    /* Clear any prior flash flags */
    __HAL_FLASH_CLEAR_FLAG(FLASH_FLAG_ALL_ERRORS);

    const uint8_t *data = (const uint8_t *)buf;
    size_t i = 0U;

    /* Write 64-bit doublewords */
    while (i + 8U <= len) {
        uint64_t dword_val;
        memcpy(&dword_val, &data[i], 8U);

        /* Pass RAM address (uint32_t)&dword_val for STM32U3 HAL */
        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr + i, (uint32_t)&dword_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
        i += 8U;
    }

    /* Write trailing bytes padded with 0xFF */
    if (i < len) {
        uint64_t dword_val = 0xFFFFFFFFFFFFFFFFULL;
        memcpy(&dword_val, &data[i], len - i);

        if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, addr + i, (uint32_t)&dword_val) != HAL_OK) {
            HAL_FLASH_Lock();
            return SYN_ERROR;
        }
    }

    HAL_FLASH_Lock();
    return SYN_OK;
}

/* ── Flash Read ─────────────────────────────────────────────────────────── */

SYN_Status syn_port_flash_read(uint32_t addr, void *buf, size_t len)
{
    if (buf == NULL) return SYN_INVALID_PARAM;
    memcpy(buf, (const void *)(uintptr_t)addr, len);
    return SYN_OK;
}










/* ── STM32 Flash demo test ─ */
typedef struct {
	uint16_t brightness;
	int16_t  offset;
	uint8_t  mode;
} MyParams;
static SYN_ParamStore store;
static MyParams params;

#define FLASH_PARAM_START (STM32U3_FLASH_BASE + 7U * STM32U3_PAGE_SIZE) /* 0x08007000 */

void stm32u385_flash_test(void)
{
    /* 1. Initialize with 2 pages (4 KB each = 8 KB total) */
    syn_param_init(&store, FLASH_PARAM_START, 2, sizeof(MyParams));

    /* 2. Load latest parameter record or defaults */
    syn_param_load(&store, &params);
    printf("Loaded -> brightness: %d, offset: %d, mode: %d\r\n",
           params.brightness, params.offset, params.mode);

    params.brightness++;
    params.offset++;
    params.mode++;

    /* 3. Save to next slot */
    SYN_Status status = syn_param_save(&store, &params);
    if (status == SYN_OK) {
        print_flash_status(&store);
    } else {
        printf("Save failed with status: %d\r\n", status);
    }
}




