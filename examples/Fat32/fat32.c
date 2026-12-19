// fat32.c

#include "fat32.h"
#include <time.h>
#include <ctype.h>
#include <errno.h>  // For error codes if needed

// Helper function for valid 8.3 characters
static int is_valid_83_char(char c) {
    return (isalnum(c) || c == '_' || c == '$' || c == '~' || c == '!' || c == '-' ||
            c == '@' || c == '#' || c == '%' || c == '^' || c == '&' || c == '(' || c == ')' ||
            c == '{' || c == '}' || c == '`');
}

static void read_sector(FAT32Volume* vol, uint32_t sector, void* buffer) {
    long offset = (long)sector * vol->bytes_per_sector;
    if (fseek(vol->file, offset, SEEK_SET) != 0) {
        fprintf(stderr, "Seek error on sector %u: %s\n", sector, strerror(errno));
        // Handle error, e.g., exit or return error
    }
    if (fread(buffer, vol->bytes_per_sector, 1, vol->file) != 1) {
        fprintf(stderr, "Read error on sector %u: %s\n", sector, strerror(errno));
    }
}

static void write_sector(FAT32Volume* vol, uint32_t sector, const void* buffer) {
    long offset = (long)sector * vol->bytes_per_sector;
    if (fseek(vol->file, offset, SEEK_SET) != 0) {
        fprintf(stderr, "Seek error on sector %u: %s\n", sector, strerror(errno));
    }
    if (fwrite(buffer, vol->bytes_per_sector, 1, vol->file) != 1) {
        fprintf(stderr, "Write error on sector %u: %s\n", sector, strerror(errno));
    }
}

static uint32_t cluster_to_sector(FAT32Volume* vol, uint32_t cluster) {
    return ((cluster - 2) * vol->sectors_per_cluster) + (vol->data_offset / vol->bytes_per_sector);
}

static uint32_t get_fat_entry(FAT32Volume* vol, uint32_t cluster) {
    return vol->fat[cluster] & CLUSTER_MASK;
}

static void set_fat_entry(FAT32Volume* vol, uint32_t cluster, uint32_t value) {
    vol->fat[cluster] = (vol->fat[cluster] & ~CLUSTER_MASK) | (value & CLUSTER_MASK);
}

static void sync_fat(FAT32Volume* vol) {
    for (uint8_t i = 0; i < vol->boot.num_fats; ++i) {
        long offset = (long)vol->fat_offset + (i * (long)vol->boot.fat_size32 * vol->bytes_per_sector);
        if (fseek(vol->file, offset, SEEK_SET) != 0) {
            fprintf(stderr, "Seek error for FAT sync: %s\n", strerror(errno));
        }
        if (fwrite(vol->fat, 4, vol->fat_entries, vol->file) != vol->fat_entries) {
            fprintf(stderr, "Write error for FAT sync: %s\n", strerror(errno));
        }
    }
}

static uint32_t find_free_cluster(FAT32Volume* vol) {
    for (uint32_t i = 2; i < vol->fat_entries; ++i) {
        if (get_fat_entry(vol, i) == CLUSTER_FREE) {
            return i;
        }
    }
    return 0;
}

static uint32_t allocate_cluster(FAT32Volume* vol, uint32_t prev_cluster) {
    uint32_t new_cluster = find_free_cluster(vol);
    if (new_cluster == 0) {
        fprintf(stderr, "allocate_cluster: No free clusters available\n");
        return 0;
    }
    printf("Allocating cluster %u\n", new_cluster);
    set_fat_entry(vol, new_cluster, CLUSTER_END);
    if (prev_cluster != 0) {
        set_fat_entry(vol, prev_cluster, new_cluster);
    }
    sync_fat(vol);
    uint32_t sector = cluster_to_sector(vol, new_cluster);
    uint8_t* zero_buf = calloc(vol->bytes_per_sector, 1);
    if (zero_buf == NULL) {
        fprintf(stderr, "allocate_cluster: Memory allocation failed\n");
        return 0;
    }
    for (uint32_t i = 0; i < vol->sectors_per_cluster; ++i) {
        write_sector(vol, sector + i, zero_buf);
    }
    free(zero_buf);
    return new_cluster;
}

static void free_cluster_chain(FAT32Volume* vol, uint32_t cluster) {
    while (cluster < CLUSTER_END) {
        uint32_t next = get_fat_entry(vol, cluster);
        set_fat_entry(vol, cluster, CLUSTER_FREE);
        cluster = next;
    }
    sync_fat(vol);
}

static uint16_t get_current_date() {
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    return ((t->tm_year - 80) << 9) | ((t->tm_mon + 1) << 5) | t->tm_mday;
}

static uint16_t get_current_time() {
    time_t now = time(NULL);
    struct tm* t = localtime(&now);
    return (t->tm_hour << 11) | (t->tm_min << 5) | (t->tm_sec / 2);
}

static int to_dos_name(const char* name, char* dos_name) {
    if (!name) {
        fprintf(stderr, "to_dos_name: NULL name provided\n");
        return 0;
    }
    printf("to_dos_name: Processing name '%s'\n", name);
    memset(dos_name, ' ', 11);
    const char* dot = strchr(name, '.');
    size_t base_len = dot ? (dot - name) : strlen(name);
    if (base_len == 0 || base_len > 8) {
        fprintf(stderr, "to_dos_name: Invalid base length %zu for '%s'\n", base_len, name);
        return 0;
    }
    for (size_t i = 0; i < base_len; ++i) {
        if (!is_valid_83_char(name[i])) {
            fprintf(stderr, "to_dos_name: Invalid character '%c' in '%s'\n", name[i], name);
            return 0;
        }
        dos_name[i] = toupper(name[i]);
    }
    if (dot) {
        size_t ext_len = strlen(dot + 1);
        if (ext_len > 3) {
            fprintf(stderr, "to_dos_name: Extension too long (%zu) in '%s'\n", ext_len, name);
            return 0;
        }
        for (size_t i = 0; i < ext_len; ++i) {
            if (!is_valid_83_char(dot[1 + i])) {
                fprintf(stderr, "to_dos_name: Invalid extension character '%c' in '%s'\n", dot[1 + i], name);
                return 0;
            }
            dos_name[8 + i] = toupper(dot[1 + i]);
        }
    }
    printf("to_dos_name: Converted '%s' to '%.11s'\n", name, dos_name);
    return 1;
}

static int find_entry_in_dir(FAT32Volume* vol, uint32_t dir_cluster, const char* name, DirectoryEntry* entry, uint32_t* entry_sector, uint32_t* entry_offset) {
    char dos_name[11];
    if (!to_dos_name(name, dos_name)) return 0;
    uint32_t current_cluster = dir_cluster;
    uint8_t* sector_buf = malloc(vol->bytes_per_sector);
    if (!sector_buf) return 0;
    while (current_cluster < CLUSTER_END) {
        uint32_t sector = cluster_to_sector(vol, current_cluster);
        for (uint32_t s = 0; s < vol->sectors_per_cluster; ++s) {
            read_sector(vol, sector + s, sector_buf);
            for (uint32_t o = 0; o < vol->bytes_per_sector; o += sizeof(DirectoryEntry)) {
                DirectoryEntry* e = (DirectoryEntry*)(sector_buf + o);
                if (e->name[0] == ENTRY_FREE) continue;
                if (e->name[0] == ENTRY_DELETED) continue;
                if (e->attr == ATTR_LFN) continue;
                if (memcmp(e->name, dos_name, 11) == 0) {
                    *entry = *e;
                    *entry_sector = sector + s;
                    *entry_offset = o;
                    free(sector_buf);
                    return 1;
                }
            }
        }
        current_cluster = get_fat_entry(vol, current_cluster);
    }
    free(sector_buf);
    return 0;
}

static int find_free_slot_in_dir(FAT32Volume* vol, uint32_t dir_cluster, uint32_t* free_sector, uint32_t* free_offset) {
    uint32_t current_cluster = dir_cluster;
    uint8_t* sector_buf = malloc(vol->bytes_per_sector);
    if (!sector_buf) {
        fprintf(stderr, "find_free_slot_in_dir: Memory allocation failed\n");
        return 0;
    }
    while (current_cluster < CLUSTER_END) {
        uint32_t sector = cluster_to_sector(vol, current_cluster);
        for (uint32_t s = 0; s < vol->sectors_per_cluster; ++s) {
            read_sector(vol, sector + s, sector_buf);
            for (uint32_t o = 0; o < vol->bytes_per_sector; o += sizeof(DirectoryEntry)) {
                uint8_t first_byte = sector_buf[o];
                if (first_byte == ENTRY_FREE || first_byte == ENTRY_DELETED) {
                    *free_sector = sector + s;
                    *free_offset = o;
                    free(sector_buf);
                    printf("Found free slot in cluster %u, sector %u, offset %u\n", current_cluster, *free_sector, *free_offset);
                    return 1;
                }
            }
        }
        uint32_t next = get_fat_entry(vol, current_cluster);
        if (next >= CLUSTER_END) {
            uint32_t new_cluster = allocate_cluster(vol, current_cluster);
            if (new_cluster == 0) {
                fprintf(stderr, "find_free_slot_in_dir: Failed to allocate new cluster for directory\n");
                free(sector_buf);
                return 0;
            }
            *free_sector = cluster_to_sector(vol, new_cluster);
            *free_offset = 0;
            free(sector_buf);
            printf("Allocated new directory cluster %u\n", new_cluster);
            return 1;
        }
        current_cluster = next;
    }
    free(sector_buf);
    fprintf(stderr, "find_free_slot_in_dir: No free slots in directory (cluster %u)\n", dir_cluster);
    return 0;
}

static int split_parent_filename(const char* path, char** parent_out, char** name_out) {
    if (!path || path[0] != '/') {
        fprintf(stderr, "split_parent_filename: Invalid path '%s'\n", path ? path : "(NULL)");
        return 0;
    }
    char* tmp = strdup(path);
    if (!tmp) {
        fprintf(stderr, "split_parent_filename: Memory allocation failed\n");
        return 0;
    }
    char* slash = strrchr(tmp, '/');
    if (!slash) {
        free(tmp);
        fprintf(stderr, "split_parent_filename: No slash found in '%s'\n", path);
        return 0;
    }
    *slash = '\0';
    char* name = strdup(slash + 1); // Allocate new string for name
    if (!name) {
        free(tmp);
        fprintf(stderr, "split_parent_filename: Memory allocation failed for name\n");
        return 0;
    }
    if (*name == '\0') {
        free(tmp);
        free(name);
        fprintf(stderr, "split_parent_filename: Empty filename in '%s'\n", path);
        return 0;
    }
    if (tmp[1] == '\0') { // Path like "/TESTDIR"
        tmp[0] = '\0'; // Set parent to empty string
    }
    printf("split_parent_filename: Path '%s' -> parent '%s', name '%s'\n", path, tmp, name);
    *parent_out = tmp;
    *name_out = name;
    return 1;
}

static uint32_t traverse_path(FAT32Volume* vol, const char* path, int is_dir) {
    if (path[0] != '/') {
        fprintf(stderr, "traverse_path: Path '%s' does not start with '/'\n", path);
        return 0;
    }
    printf("traverse_path: Processing path '%s'\n", path);
    uint32_t current_cluster = vol->root_cluster;
    char* path_copy = strdup(path + 1);
    if (!path_copy) {
        fprintf(stderr, "traverse_path: Memory allocation failed\n");
        return 0;
    }
    char* token = strtok(path_copy, "/");
    while (token) {
        printf("traverse_path: Checking component '%s' in cluster %u\n", token, current_cluster);
        DirectoryEntry entry;
        uint32_t dummy_sector, dummy_offset;
        if (!find_entry_in_dir(vol, current_cluster, token, &entry, &dummy_sector, &dummy_offset)) {
            fprintf(stderr, "traverse_path: Component '%s' not found in cluster %u\n", token, current_cluster);
            free(path_copy);
            return 0;
        }
        if ((entry.attr & ATTR_DIRECTORY) == 0 && is_dir) {
            fprintf(stderr, "traverse_path: Component '%s' is not a directory\n", token);
            free(path_copy);
            return 0;
        }
        uint32_t next_cluster = (entry.first_cluster_hi << 16) | entry.first_cluster_lo;
        char* next_token = strtok(NULL, "/"); // Fixed typo
        if (next_token == NULL && !is_dir) {
            free(path_copy);
            printf("traverse_path: Returning parent cluster %u for file\n", current_cluster);
            return current_cluster;
        }
        current_cluster = next_cluster;
        token = next_token;
    }
    free(path_copy);
    printf("traverse_path: Path '%s' resolved to cluster %u\n", path, current_cluster);
    return current_cluster;
}

static void init_dir_entries(FAT32Volume* vol, uint32_t dir_cluster, uint32_t parent_cluster) {
    uint32_t sector = cluster_to_sector(vol, dir_cluster);
    uint8_t* sector_buf = calloc(vol->bytes_per_sector, 1);
    if (!sector_buf) return;

    DirectoryEntry dot;
    memset(&dot, 0, sizeof(dot));
    memcpy(dot.name, ".          ", 11);
    dot.attr = ATTR_DIRECTORY;
    dot.first_cluster_lo = dir_cluster & 0xFFFF;
    dot.first_cluster_hi = dir_cluster >> 16;
    dot.create_date = get_current_date();
    dot.create_time = get_current_time();
    dot.modify_date = dot.create_date;
    dot.modify_time = dot.create_time;
    dot.access_date = dot.create_date;
    memcpy(sector_buf, &dot, sizeof(dot));

    DirectoryEntry dotdot;
    memset(&dotdot, 0, sizeof(dotdot));
    memcpy(dotdot.name, "..         ", 11);
    dotdot.attr = ATTR_DIRECTORY;
    dotdot.first_cluster_lo = parent_cluster & 0xFFFF;
    dotdot.first_cluster_hi = parent_cluster >> 16;
    dotdot.create_date = dot.create_date;
    dotdot.create_time = dot.create_time;
    dotdot.modify_date = dot.create_date;
    dotdot.modify_time = dot.create_time;
    dotdot.access_date = dot.create_date;
    memcpy(sector_buf + sizeof(dot), &dotdot, sizeof(dotdot));

    write_sector(vol, sector, sector_buf);
    free(sector_buf);
}

FAT32Volume* mount_fat32(const char* image_path) {
    FAT32Volume* vol = malloc(sizeof(FAT32Volume));
    if (!vol) return NULL;
    vol->file = fopen(image_path, "rb+");
    if (!vol->file) {
        free(vol);
        return NULL;
    }
    if (fread(&vol->boot, sizeof(FAT32BootSector), 1, vol->file) != 1) {
        fclose(vol->file);
        free(vol);
        return NULL;
    }
    if (strncmp(vol->boot.fs_type, "FAT32   ", 8) != 0) {
        fclose(vol->file);
        free(vol);
        return NULL;
    }
    vol->bytes_per_sector = vol->boot.bytes_per_sector;
    vol->sectors_per_cluster = vol->boot.sectors_per_cluster;
    vol->root_cluster = vol->boot.root_cluster;
    uint32_t reserved = vol->boot.reserved_sectors;
    uint32_t fat_size = vol->boot.fat_size32;
    // Overflow check
    uint64_t fat_offset64 = (uint64_t)reserved * vol->bytes_per_sector;
    uint64_t data_offset64 = fat_offset64 + (uint64_t)vol->boot.num_fats * fat_size * vol->bytes_per_sector;
    if (fat_offset64 > UINT32_MAX || data_offset64 > UINT32_MAX) {
        fclose(vol->file);
        free(vol);
        return NULL;
    }
    vol->fat_offset = (uint32_t)fat_offset64;
    vol->data_offset = (uint32_t)data_offset64;
    uint64_t fat_bytes = (uint64_t)fat_size * vol->bytes_per_sector;
    if (fat_bytes % 4 != 0 || fat_bytes / 4 > UINT32_MAX) {
        fclose(vol->file);
        free(vol);
        return NULL;
    }
    vol->fat_entries = (uint32_t)(fat_bytes / 4);
    vol->fat = malloc(vol->fat_entries * 4);
    if (!vol->fat) {
        fclose(vol->file);
        free(vol);
        return NULL;
    }
    if (fseek(vol->file, (long)vol->fat_offset, SEEK_SET) != 0 ||
        fread(vol->fat, 4, vol->fat_entries, vol->file) != vol->fat_entries) {
        free(vol->fat);
        fclose(vol->file);
        free(vol);
        return NULL;
    }
    return vol;
}

void unmount_fat32(FAT32Volume* vol) {
    if (!vol) return;
    sync_fat(vol);
    free(vol->fat);
    fclose(vol->file);
    free(vol);
}

void list_directory(FAT32Volume* vol, const char* path) {
    uint32_t dir_cluster = traverse_path(vol, path, 1);
    if (dir_cluster == 0) {
        printf("Directory not found: %s\n", path);
        return;
    }
    uint32_t current_cluster = dir_cluster;
    uint8_t* sector_buf = malloc(vol->bytes_per_sector);
    if (!sector_buf) return;
    printf("Listing %s:\n", path);
    while (current_cluster < CLUSTER_END) {
        uint32_t sector = cluster_to_sector(vol, current_cluster);
        for (uint32_t s = 0; s < vol->sectors_per_cluster; ++s) {
            read_sector(vol, sector + s, sector_buf);
            for (uint32_t o = 0; o < vol->bytes_per_sector; o += sizeof(DirectoryEntry)) {
                DirectoryEntry* e = (DirectoryEntry*)(sector_buf + o);
                if (e->name[0] == ENTRY_FREE) break;
                if (e->name[0] == ENTRY_DELETED) continue;
                if (e->attr == ATTR_LFN) continue;
                char name[13] = {0};
                strncpy(name, e->name, 8);
                int name_len = strnlen(name, 8);
                if (e->ext[0] != ' ') {
                    name[name_len] = '.';
                    strncpy(name + name_len + 1, e->ext, 3);
                }
                // Trim trailing spaces
                for (int i = strlen(name) - 1; i >= 0; --i) {
                    if (name[i] == ' ') name[i] = '\0';
                }
                printf("%s %s (%u bytes)\n", (e->attr & ATTR_DIRECTORY) ? "[DIR]" : "[FILE]", name, e->file_size);
            }
        }
        current_cluster = get_fat_entry(vol, current_cluster);
    }
    free(sector_buf);
}

int read_file(FAT32Volume* vol, const char* path, void** buffer, size_t* size) {
    char* parent_path = NULL;
    char* filename = NULL;
    if (!split_parent_filename(path, &parent_path, &filename)) return 0;

    uint32_t dir_cluster = (parent_path[0] == '\0') ? vol->root_cluster : traverse_path(vol, parent_path, 1);
    free(parent_path);
    if (dir_cluster == 0) return 0;

    DirectoryEntry entry;
    uint32_t dummy_sector, dummy_offset;
    if (!find_entry_in_dir(vol, dir_cluster, filename, &entry, &dummy_sector, &dummy_offset)) return 0;
    if (entry.attr & ATTR_DIRECTORY) return 0;

    *size = entry.file_size;
    if (*size == 0) {
        *buffer = NULL;
        return 1;
    }
    *buffer = malloc(*size);
    if (!*buffer) return 0;

    uint8_t* ptr = *buffer;
    size_t remaining = *size;
    uint32_t current_cluster = (entry.first_cluster_hi << 16) | entry.first_cluster_lo;
    uint32_t cluster_size = vol->sectors_per_cluster * vol->bytes_per_sector;
    uint8_t* sector_buf = malloc(vol->bytes_per_sector);
    if (!sector_buf) {
        free(*buffer);
        return 0;
    }
    while (remaining > 0 && current_cluster < CLUSTER_END) {
        uint32_t sector = cluster_to_sector(vol, current_cluster);
        size_t to_read = (remaining < cluster_size) ? remaining : cluster_size;
        for (uint32_t s = 0; s < vol->sectors_per_cluster && to_read > 0; ++s) {
            size_t sec_read = (to_read < vol->bytes_per_sector) ? to_read : vol->bytes_per_sector;
            read_sector(vol, sector + s, sector_buf);
            memcpy(ptr, sector_buf, sec_read);
            ptr += sec_read;
            to_read -= sec_read;
            remaining -= sec_read;
        }
        current_cluster = get_fat_entry(vol, current_cluster);
    }
    free(sector_buf);
    return 1;
}

int write_file(FAT32Volume* vol, const char* path, const void* buffer, size_t size) {
    char* parent_path = NULL;
    char* filename = NULL;
    if (!split_parent_filename(path, &parent_path, &filename)) return 0;

    uint32_t dir_cluster = (parent_path[0] == '\0') ? vol->root_cluster : traverse_path(vol, parent_path, 1);
    free(parent_path);
    if (dir_cluster == 0) return 0;

    DirectoryEntry entry;
    uint32_t entry_sector = 0, entry_offset = 0;
    int exists = find_entry_in_dir(vol, dir_cluster, filename, &entry, &entry_sector, &entry_offset);
    uint32_t first_cluster = 0;
    if (exists) {
        if (entry.attr & ATTR_DIRECTORY) return 0;
        first_cluster = (entry.first_cluster_hi << 16) | entry.first_cluster_lo;
        free_cluster_chain(vol, first_cluster);
        first_cluster = 0;
    } else {
        if (!find_free_slot_in_dir(vol, dir_cluster, &entry_sector, &entry_offset)) return 0;
        memset(&entry, 0, sizeof(entry));
        char dos_name[11];
        if (!to_dos_name(filename, dos_name)) return 0;
        memcpy(entry.name, dos_name, 11);
        entry.attr = ATTR_ARCHIVE;
    }
    entry.file_size = size;
    entry.create_date = get_current_date();
    entry.create_time = get_current_time();
    entry.modify_date = entry.create_date;
    entry.modify_time = entry.create_time;
    entry.access_date = entry.create_date;

    const uint8_t* ptr = buffer;
    size_t remaining = size;
    uint32_t current_cluster = 0;
    uint32_t last_cluster = 0;
    uint32_t cluster_size = vol->sectors_per_cluster * vol->bytes_per_sector;
    uint8_t* sector_buf = malloc(vol->bytes_per_sector);
    if (!sector_buf) return 0;
    while (remaining > 0) {
        uint32_t new_cluster = allocate_cluster(vol, last_cluster);
        if (new_cluster == 0) {
            free(sector_buf);
            return 0;
        }
        if (first_cluster == 0) first_cluster = new_cluster;
        current_cluster = new_cluster;
        uint32_t sector = cluster_to_sector(vol, current_cluster);
        size_t to_write = (remaining < cluster_size) ? remaining : cluster_size;
        for (uint32_t s = 0; s < vol->sectors_per_cluster && to_write > 0; ++s) {
            size_t sec_write = (to_write < vol->bytes_per_sector) ? to_write : vol->bytes_per_sector;
            memcpy(sector_buf, ptr, sec_write);
            if (sec_write < vol->bytes_per_sector) memset(sector_buf + sec_write, 0, vol->bytes_per_sector - sec_write);
            write_sector(vol, sector + s, sector_buf);
            ptr += sec_write;
            to_write -= sec_write;
            remaining -= sec_write;
        }
        last_cluster = current_cluster;
    }
    free(sector_buf);
    entry.first_cluster_lo = first_cluster & 0xFFFF;
    entry.first_cluster_hi = first_cluster >> 16;
    sector_buf = malloc(vol->bytes_per_sector);
    if (!sector_buf) return 0;
    read_sector(vol, entry_sector, sector_buf);
    memcpy(sector_buf + entry_offset, &entry, sizeof(entry));
    write_sector(vol, entry_sector, sector_buf);
    free(sector_buf);
    return 1;
}

int create_directory(FAT32Volume* vol, const char* path) {
    if (!vol || !path) {
        fprintf(stderr, "create_directory: Invalid volume or path\n");
        return 0;
    }
    printf("create_directory: Attempting to create '%s'\n", path);
    char* parent_path = NULL;
    char* dirname = NULL;
    if (!split_parent_filename(path, &parent_path, &dirname)) {
        fprintf(stderr, "create_directory: Invalid path format: '%s'\n", path);
        return 0;
    }
    uint32_t parent_cluster = (parent_path[0] == '\0') ? vol->root_cluster : traverse_path(vol, parent_path, 1);
    if (parent_cluster == 0) {
        fprintf(stderr, "create_directory: Parent directory not found or invalid root cluster: %u\n", vol->root_cluster);
        free(parent_path);
        free(dirname);
        return 0;
    }
    printf("create_directory: Parent cluster for '%s' is %u\n", dirname, parent_cluster);

    DirectoryEntry entry;
    uint32_t dummy_sector, dummy_offset;
    if (find_entry_in_dir(vol, parent_cluster, dirname, &entry, &dummy_sector, &dummy_offset)) {
        fprintf(stderr, "create_directory: Directory '%s' already exists\n", dirname);
        free(parent_path);
        free(dirname);
        return 0;
    }

    uint32_t entry_sector, entry_offset;
    if (!find_free_slot_in_dir(vol, parent_cluster, &entry_sector, &entry_offset)) {
        fprintf(stderr, "create_directory: No free slot in directory (cluster %u)\n", parent_cluster);
        free(parent_path);
        free(dirname);
        return 0;
    }

    uint32_t new_cluster = allocate_cluster(vol, 0);
    if (new_cluster == 0) {
        fprintf(stderr, "create_directory: Failed to allocate new cluster\n");
        free(parent_path);
        free(dirname);
        return 0;
    }

    memset(&entry, 0, sizeof(entry));
    char dos_name[11];
    if (!to_dos_name(dirname, dos_name)) {
        fprintf(stderr, "create_directory: Invalid 8.3 filename: '%s'\n", dirname);
        free_cluster_chain(vol, new_cluster);
        free(parent_path);
        free(dirname);
        return 0;
    }
    memcpy(entry.name, dos_name, 11);
    entry.attr = ATTR_DIRECTORY;
    entry.first_cluster_lo = new_cluster & 0xFFFF;
    entry.first_cluster_hi = new_cluster >> 16;
    entry.create_date = get_current_date();
    entry.create_time = get_current_time();
    entry.modify_date = entry.create_date;
    entry.modify_time = entry.create_time;
    entry.access_date = entry.create_date;

    uint8_t* sector_buf = malloc(vol->bytes_per_sector);
    if (!sector_buf) {
        fprintf(stderr, "create_directory: Memory allocation failed for sector buffer\n");
        free_cluster_chain(vol, new_cluster);
        free(parent_path);
        free(dirname);
        return 0;
    }
    read_sector(vol, entry_sector, sector_buf);
    memcpy(sector_buf + entry_offset, &entry, sizeof(entry));
    write_sector(vol, entry_sector, sector_buf);
    free(sector_buf);

    init_dir_entries(vol, new_cluster, parent_cluster);
    printf("create_directory: Created '%s' successfully\n", path);
    free(parent_path);
    free(dirname);
    return 1;
}
