//
// Created by root on 11/26/25.
//
#include "file_reader.h"
#include "tested_declarations.h"
#include "rdebug.h"
#include "tested_declarations.h"
#include "rdebug.h"

int validate_directory_name(const char *name) {
    if (!name) return 0;
    while (*name) {
        unsigned char c = (unsigned char) *name;
        int is_ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')|| strchr("!#$%&'()-@^_`{}~\\/. ", c);
        if (!is_ok) return 0;
        name++;
    }
    return 1;
}


struct dir_t *dir_open(struct volume_t *pvolume, const char *dir_path) {
    if (!pvolume || !pvolume->pdisk || !pvolume->pdisk->fptr || !dir_path) {
        errno = EFAULT;
        return NULL;
    }

    if (!validate_directory_name(dir_path)) {
        errno = EFAULT;
        return NULL;
    }

    dir_t *dir = calloc(1, sizeof(dir_t));
    if (!dir) {
        errno = ENOMEM;
        return NULL;
    }

    dir->pvolume = pvolume;
    dir->position = 0;

    char *path = strdup(dir_path);
    if (!path) {
        free(dir);
        errno = ENOMEM;
        return NULL;
    }

    char *token = strtok(path, "\\");

    /* ROOT */
    if (!token) {
        dir->clusters_chain = NULL;
        free(path);
        return dir;
    }

    uint32_t root_sectors =
            (pvolume->super_sector.max_files_number_in_root_director * sizeof(file_dir_struct_t)
             + PHYSICAL_SECTOR_SIZE - 1) / PHYSICAL_SECTOR_SIZE;

    uint8_t sector[PHYSICAL_SECTOR_SIZE];

    uint8_t *fat = calloc(pvolume->super_sector.fat_size_in_sectors, PHYSICAL_SECTOR_SIZE);
    if (!fat) {
        free(dir);
        free(path);
        errno = ENOMEM;
        return NULL;
    }

    if (disk_read(pvolume->pdisk, pvolume->fat1_start, fat,
                  pvolume->super_sector.fat_size_in_sectors)
        != (int)pvolume->super_sector.fat_size_in_sectors) {

        free(fat);
        free(dir);
        free(path);
        return NULL;
    }

    file_dir_struct_t current_dir;
    int found = 0;

    /* szukanie pierwszego katalogu w root */
    for (uint32_t i = 0; i < root_sectors && !found; i++) {
        disk_read(pvolume->pdisk, pvolume->root_dir_start_lba + i, sector, 1);

        for (unsigned long j = 0; j < PHYSICAL_SECTOR_SIZE / sizeof(file_dir_struct_t); j++) {
            file_dir_struct_t *e = (void *)(sector + j * sizeof(*e));
            if ((uint8_t)e->name[0] == 0x00 || (uint8_t)e->name[0] == 0xE5)
                continue;

            if (fat_name_cmp(e->name, token) == 0) {
                if (!(e->attributes & 0x10)) {
                    errno = ENOTDIR;
                    goto error;
                }
                current_dir = *e;
                found = 1;
                break;
            }
        }
    }

    if (!found) {
        errno = ENOENT;
        goto error;
    }

    /* iteracja po kolejnych poziomach */
    while (token) {
        uint32_t first_cluster =
                ((uint32_t)current_dir.cluster_high << 16) | current_dir.cluster_low;

        dir->clusters_chain = get_chain_fat16(
                fat,
                pvolume->super_sector.fat_size_in_sectors * PHYSICAL_SECTOR_SIZE,
                first_cluster
        );

        if (!dir->clusters_chain) {
            errno = EFAULT;
            goto error;
        }

        dir->dir_struct = current_dir;
        dir->position = 0;

        token = strtok(NULL, "\\");
        if (!token)
            break;

        dir_entry_t entry;
        found = 0;

        while (dir_read(dir, &entry) == 0) {
            if (fat_name_cmp(entry.dir_struct.name, token) == 0) {
                if (!(entry.dir_struct.attributes & 0x10)) {
                    errno = ENOTDIR;
                    goto error;
                }
                current_dir = entry.dir_struct;
                found = 1;
                break;
            }
        }

        if (!found) {
            errno = ENOENT;
            goto error;
        }

        free(dir->clusters_chain->clusters);
        free(dir->clusters_chain);
        dir->clusters_chain = NULL;
    }

    free(fat);
    free(path);
    return dir;

    error:
    if (dir->clusters_chain) {
        free(dir->clusters_chain->clusters);
        free(dir->clusters_chain);
    }
    free(fat);
    free(path);
    free(dir);
    return NULL;
}

int dir_read(struct dir_t *pdir, struct dir_entry_t *pentry) {
    if (!pdir || !pdir->pvolume || !pdir->pvolume->pdisk || !pdir->pvolume->pdisk->fptr) {
        errno = EFAULT;
        return -1;
    }
    file_dir_struct_t buffer;
    uint8_t sector_buffer[PHYSICAL_SECTOR_SIZE];

    while (1) {
        if (pdir->clusters_chain == NULL) {
            size_t root_size = pdir->pvolume->super_sector.max_files_number_in_root_director * sizeof(file_dir_struct_t);
            if ((size_t) pdir->position >= root_size) {
                return 0;
            }

            uint32_t sector_offset = pdir->position / PHYSICAL_SECTOR_SIZE;
            lba_t sector_to_read = pdir->pvolume->root_dir_start_lba + sector_offset;
            if (disk_read(pdir->pvolume->pdisk, sector_to_read, sector_buffer, 1) != 1) {
                errno = EIO;
                return -1;
            }
        } else {

            uint32_t cluster_size = pdir->pvolume->super_sector.sectors_per_cluster * PHYSICAL_SECTOR_SIZE;
            uint32_t cluster_index = pdir->position / cluster_size;

            if (cluster_index >= pdir->clusters_chain->size) {
                return 0;
            }

            uint16_t current_cluster = pdir->clusters_chain->clusters[cluster_index];
            uint32_t offset_in_cluster = pdir->position % cluster_size;
            uint32_t sector_index_in_cluster = offset_in_cluster / PHYSICAL_SECTOR_SIZE;
            lba_t sector_to_read = pdir->pvolume->data_start_lba + ((current_cluster - 2) * pdir->pvolume->super_sector.sectors_per_cluster) + sector_index_in_cluster;
            if (disk_read(pdir->pvolume->pdisk, sector_to_read, sector_buffer, 1) != 1) {
                errno = EIO;
                return -1;
            }
        }
        uint32_t offset_in_sector = pdir->position % PHYSICAL_SECTOR_SIZE;
        memcpy(&buffer, sector_buffer + offset_in_sector, sizeof(file_dir_struct_t));

        pdir->position += sizeof(file_dir_struct_t);

        if (buffer.name[0] == 0x00) {
            return 1;
        }
        if ((uint8_t) buffer.name[0] == 0xE5) {
            continue;
        }
        if (buffer.attributes == 0x0F) {
            continue;
        }
        if (buffer.attributes & 0x08) {
            continue;
        }

        break;
    }

    memset(pentry->name, 0, 13);
    int destination_iterator = 0;
    for (int i = 0; i < 8; i++) {
        if (buffer.name[i] != ' ') {
            pentry->name[destination_iterator++] = buffer.name[i];
        } else {
            break;
        }
    }

    if (buffer.name[8] != ' ') {
        pentry->name[destination_iterator++] = '.';
        for (int i = 8; i < 11; i++) {
            if (buffer.name[i] != ' ') {
                pentry->name[destination_iterator++] = buffer.name[i];
            } else {
                break;
            }
        }
    }

    pentry->size = buffer.size;
    pentry->is_directory = (buffer.attributes & 0x10) ? 1 : 0;
    pentry->is_readonly = (buffer.attributes & 0x01) ? 1 : 0;
    pentry->is_hidden = (buffer.attributes & 0x02) ? 1 : 0;
    pentry->is_system = (buffer.attributes & 0x04) ? 1 : 0;
    pentry->is_archived = (buffer.attributes & 0x20) ? 1 : 0;
    pentry->dir_struct = buffer;
    return 0;
}

int dir_close(struct dir_t *pdir) {
    if (!pdir || !pdir->pvolume || !pdir->pvolume->pdisk) {
        errno = EFAULT;
        return -1;
    }
    if (pdir->clusters_chain && pdir->clusters_chain->clusters) {
        free(pdir->clusters_chain->clusters);
    }
    if (pdir->clusters_chain) {
        free(pdir->clusters_chain);
    }
    free(pdir);
    return 0;
}



