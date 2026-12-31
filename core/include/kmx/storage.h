/* KEYMATRIX - Atomic A/B NOR Flash persistence with CRC32 + Foreign Magic Guard + SysEx */
#ifndef KMX_STORAGE_H
#define KMX_STORAGE_H

#include "kmx/types.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef enum {
    KMX_STORE_OK = 0,
    KMX_STORE_ERR_IO,
    KMX_STORE_ERR_FOREIGN
} kmx_storage_result_t;

typedef struct {
    bool   (*read)(uint32_t slot, uint32_t offset, void *dst, size_t len);
    bool   (*erase_slot)(uint32_t slot);
    bool   (*write)(uint32_t slot, uint32_t offset, const void *src, size_t len);
    uint32_t slot_count;
} kmx_storage_io_t;

uint32_t             kmx_crc32(const void *data, size_t len);
bool                 kmx_storage_load(const kmx_storage_io_t *io, kmx_save_t *out_save, uint32_t *out_seq_gen);
kmx_storage_result_t kmx_storage_save(const kmx_storage_io_t *io, const kmx_save_t *save, bool force_overwrite_foreign);

#endif
