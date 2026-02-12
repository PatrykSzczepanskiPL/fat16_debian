//
// Created by pat20 on 25.11.2025.
//

#include "file_reader.h"
#include "tested_declarations.h"
#include "rdebug.h"
#include "tested_declarations.h"
#include "rdebug.h"

struct disk_t *disk_open_from_file(const char *volume_file_name) {
    if (!volume_file_name) {
        errno = EFAULT;
        return NULL;
    }
    FILE *temp_ptr = fopen(volume_file_name, "rb");
    if (!temp_ptr) {
        errno = ENOENT;
        return NULL;
    }

    disk_t *disk_ptr = (disk_t *) calloc(1, sizeof(disk_t));
    if (!disk_ptr) {
        fclose(temp_ptr);
        errno = ENOMEM;
        return NULL;
    }

    disk_ptr->fptr = temp_ptr;
    fseek(disk_ptr->fptr, 0, SEEK_END);
    disk_ptr->sector_count = ftell(disk_ptr->fptr) / PHYSICAL_SECTOR_SIZE;
    fseek(disk_ptr->fptr, 0, SEEK_SET);
    return disk_ptr;
}


int disk_read(struct disk_t *pdisk, int32_t first_sector, void *buffer, int32_t sectors_to_read) {
    if (!pdisk || !pdisk->fptr) {
        errno = EFAULT;
        return -1;
    }

    if ((lba_t) sectors_to_read + first_sector > (lba_t) pdisk->sector_count) {
        errno = ERANGE;
        return -1;
    }

    fseek(pdisk->fptr, first_sector * PHYSICAL_SECTOR_SIZE, SEEK_SET);
    if (fread(buffer, PHYSICAL_SECTOR_SIZE, sectors_to_read, pdisk->fptr) != (unsigned long long) sectors_to_read) {
        return -1;
    }
    fseek(pdisk->fptr, 0, SEEK_SET);

    return sectors_to_read;
}

int disk_close(struct disk_t *pdisk) {
    if (!pdisk) {
        errno = EFAULT;
        return -1;
    }
    fclose(pdisk->fptr);
    pdisk->fptr = NULL;
    free(pdisk);
    return 0;
}



