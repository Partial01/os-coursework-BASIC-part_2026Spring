#include "oslab.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FS_IMAGE "fs.img"
#define FS_MAGIC 0x4F534653u
#define FS_BLOCK_SIZE 64
#define FS_MAX_BLOCKS 128
#define FS_MAX_FILES 16
#define FS_DIRECT_BLOCKS 8
#define FS_NAME_LEN 32

typedef struct {
    uint32_t magic;
    uint32_t block_size;
    uint32_t max_blocks;
    uint32_t max_files;
    uint32_t direct_blocks;
} SuperBlock;

typedef struct {
    uint8_t used;
    char name[FS_NAME_LEN];
    uint32_t size;
    uint32_t block_count;
    uint32_t blocks[FS_DIRECT_BLOCKS];
} FileEntry;

typedef struct {
    SuperBlock sb;
    uint8_t bitmap[FS_MAX_BLOCKS];
    FileEntry files[FS_MAX_FILES];
} FsMeta;

static long data_offset(int block)
{
    return (long)sizeof(SuperBlock) + FS_MAX_BLOCKS +
           (long)sizeof(FileEntry) * FS_MAX_FILES + (long)block * FS_BLOCK_SIZE;
}

static int write_meta(FILE *disk, const FsMeta *meta)
{
    if (fseek(disk, 0, SEEK_SET) != 0) {
        return -1;
    }
    if (fwrite(&meta->sb, sizeof(meta->sb), 1, disk) != 1 ||
        fwrite(meta->bitmap, sizeof(meta->bitmap), 1, disk) != 1 ||
        fwrite(meta->files, sizeof(meta->files), 1, disk) != 1) {
        return -1;
    }
    fflush(disk);
    return 0;
}

static int read_meta(FILE *disk, FsMeta *meta)
{
    if (fseek(disk, 0, SEEK_SET) != 0) {
        return -1;
    }
    if (fread(&meta->sb, sizeof(meta->sb), 1, disk) != 1 ||
        fread(meta->bitmap, sizeof(meta->bitmap), 1, disk) != 1 ||
        fread(meta->files, sizeof(meta->files), 1, disk) != 1) {
        return -1;
    }
    if (meta->sb.magic != FS_MAGIC || meta->sb.block_size != FS_BLOCK_SIZE ||
        meta->sb.max_blocks != FS_MAX_BLOCKS || meta->sb.max_files != FS_MAX_FILES) {
        return -1;
    }
    return 0;
}

static FILE *open_disk(FsMeta *meta)
{
    FILE *disk = fopen(FS_IMAGE, "r+b");
    if (disk == NULL) {
        printf("File system is not formatted. Run 'format' first.\n");
        return NULL;
    }
    if (read_meta(disk, meta) != 0) {
        printf("Invalid fs.img. Run 'format' to reinitialize it.\n");
        fclose(disk);
        return NULL;
    }
    return disk;
}

static int fs_format(void)
{
    FILE *disk = fopen(FS_IMAGE, "w+b");
    FsMeta meta;
    uint8_t zero[FS_BLOCK_SIZE];
    int i;

    if (disk == NULL) {
        perror(FS_IMAGE);
        return -1;
    }

    memset(&meta, 0, sizeof(meta));
    meta.sb.magic = FS_MAGIC;
    meta.sb.block_size = FS_BLOCK_SIZE;
    meta.sb.max_blocks = FS_MAX_BLOCKS;
    meta.sb.max_files = FS_MAX_FILES;
    meta.sb.direct_blocks = FS_DIRECT_BLOCKS;
    memset(zero, 0, sizeof(zero));

    if (write_meta(disk, &meta) != 0) {
        fclose(disk);
        return -1;
    }
    for (i = 0; i < FS_MAX_BLOCKS; i++) {
        if (fwrite(zero, sizeof(zero), 1, disk) != 1) {
            fclose(disk);
            return -1;
        }
    }
    fclose(disk);
    printf("format -> ok (%s, %d blocks x %d bytes)\n",
           FS_IMAGE, FS_MAX_BLOCKS, FS_BLOCK_SIZE);
    return 0;
}

static int find_file(const FsMeta *meta, const char *name)
{
    int i;
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (meta->files[i].used && strcmp(meta->files[i].name, name) == 0) {
            return i;
        }
    }
    return -1;
}

static int find_free_entry(const FsMeta *meta)
{
    int i;
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (!meta->files[i].used) {
            return i;
        }
    }
    return -1;
}

static int count_free_blocks(const FsMeta *meta)
{
    int i;
    int count = 0;
    for (i = 0; i < FS_MAX_BLOCKS; i++) {
        if (!meta->bitmap[i]) {
            count++;
        }
    }
    return count;
}

static void free_entry_blocks(FsMeta *meta, FileEntry *entry)
{
    uint32_t i;
    for (i = 0; i < entry->block_count; i++) {
        if (entry->blocks[i] < FS_MAX_BLOCKS) {
            meta->bitmap[entry->blocks[i]] = 0;
        }
    }
    entry->size = 0;
    entry->block_count = 0;
    memset(entry->blocks, 0, sizeof(entry->blocks));
}

static int allocate_blocks(FsMeta *meta, FileEntry *entry, int needed)
{
    int i;
    entry->block_count = 0;
    for (i = 0; i < FS_MAX_BLOCKS && (int)entry->block_count < needed; i++) {
        if (!meta->bitmap[i]) {
            meta->bitmap[i] = 1;
            entry->blocks[entry->block_count++] = (uint32_t)i;
        }
    }
    return (int)entry->block_count == needed ? 0 : -1;
}

static void fs_create(const char *name)
{
    FsMeta meta;
    FILE *disk = open_disk(&meta);
    int slot;

    if (disk == NULL) {
        return;
    }
    if (strlen(name) == 0 || strlen(name) >= FS_NAME_LEN) {
        printf("create %s -> failed: invalid name\n", name);
        fclose(disk);
        return;
    }
    if (find_file(&meta, name) >= 0) {
        printf("create %s -> failed: file already exists\n", name);
        fclose(disk);
        return;
    }
    slot = find_free_entry(&meta);
    if (slot < 0) {
        printf("create %s -> failed: file table is full\n", name);
        fclose(disk);
        return;
    }
    memset(&meta.files[slot], 0, sizeof(meta.files[slot]));
    meta.files[slot].used = 1;
    snprintf(meta.files[slot].name, sizeof(meta.files[slot].name), "%s", name);
    write_meta(disk, &meta);
    fclose(disk);
    printf("create %s -> ok\n", name);
}

static void fs_write(const char *name, const char *content)
{
    FsMeta meta;
    FILE *disk = open_disk(&meta);
    FileEntry *entry;
    size_t len = strlen(content);
    int file_index;
    int needed = (int)((len + FS_BLOCK_SIZE - 1) / FS_BLOCK_SIZE);
    int i;

    if (disk == NULL) {
        return;
    }
    file_index = find_file(&meta, name);
    if (file_index < 0) {
        printf("write %s -> failed: file not found\n", name);
        fclose(disk);
        return;
    }
    if (needed > FS_DIRECT_BLOCKS) {
        printf("write %s -> failed: content too large (max %d bytes)\n",
               name, FS_DIRECT_BLOCKS * FS_BLOCK_SIZE);
        fclose(disk);
        return;
    }

    entry = &meta.files[file_index];
    free_entry_blocks(&meta, entry);
    if (count_free_blocks(&meta) < needed || allocate_blocks(&meta, entry, needed) != 0) {
        printf("write %s -> failed: not enough data blocks\n", name);
        fclose(disk);
        return;
    }

    entry->size = (uint32_t)len;
    for (i = 0; i < needed; i++) {
        uint8_t block[FS_BLOCK_SIZE];
        size_t offset = (size_t)i * FS_BLOCK_SIZE;
        size_t remain = len > offset ? len - offset : 0;
        size_t chunk = remain > FS_BLOCK_SIZE ? FS_BLOCK_SIZE : remain;

        memset(block, 0, sizeof(block));
        if (chunk > 0) {
            memcpy(block, content + offset, chunk);
        }
        fseek(disk, data_offset((int)entry->blocks[i]), SEEK_SET);
        fwrite(block, sizeof(block), 1, disk);
    }
    write_meta(disk, &meta);
    fclose(disk);
    printf("write %s -> ok (%zu bytes, %d blocks)\n", name, len, needed);
}

static void fs_read(const char *name)
{
    FsMeta meta;
    FILE *disk = open_disk(&meta);
    int file_index;
    uint32_t i;
    uint32_t remaining;

    if (disk == NULL) {
        return;
    }
    file_index = find_file(&meta, name);
    if (file_index < 0) {
        printf("read %s -> failed: file not found\n", name);
        fclose(disk);
        return;
    }

    printf("read %s -> ", name);
    remaining = meta.files[file_index].size;
    for (i = 0; i < meta.files[file_index].block_count; i++) {
        uint8_t block[FS_BLOCK_SIZE + 1];
        uint32_t chunk = remaining > FS_BLOCK_SIZE ? FS_BLOCK_SIZE : remaining;
        fseek(disk, data_offset((int)meta.files[file_index].blocks[i]), SEEK_SET);
        fread(block, FS_BLOCK_SIZE, 1, disk);
        block[chunk] = '\0';
        printf("%s", block);
        remaining -= chunk;
    }
    printf("\n");
    fclose(disk);
}

static void fs_delete(const char *name)
{
    FsMeta meta;
    FILE *disk = open_disk(&meta);
    int file_index;

    if (disk == NULL) {
        return;
    }
    file_index = find_file(&meta, name);
    if (file_index < 0) {
        printf("delete %s -> failed: file not found\n", name);
        fclose(disk);
        return;
    }
    free_entry_blocks(&meta, &meta.files[file_index]);
    memset(&meta.files[file_index], 0, sizeof(meta.files[file_index]));
    write_meta(disk, &meta);
    fclose(disk);
    printf("delete %s -> ok\n", name);
}

static void fs_ls(void)
{
    FsMeta meta;
    FILE *disk = open_disk(&meta);
    int i;
    int any = 0;

    if (disk == NULL) {
        return;
    }
    printf("ls:\n");
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (meta.files[i].used) {
            printf("  %-16s size=%u blocks=%u\n",
                   meta.files[i].name, meta.files[i].size, meta.files[i].block_count);
            any = 1;
        }
    }
    if (!any) {
        printf("  (empty)\n");
    }
    fclose(disk);
}

static void fs_stat(void)
{
    FsMeta meta;
    FILE *disk = open_disk(&meta);
    int i;
    int used_files = 0;

    if (disk == NULL) {
        return;
    }
    for (i = 0; i < FS_MAX_FILES; i++) {
        if (meta.files[i].used) {
            used_files++;
        }
    }
    printf("stat:\n");
    printf("  image: %s\n", FS_IMAGE);
    printf("  block size: %u\n", meta.sb.block_size);
    printf("  blocks: %u total, %d free, %d used\n",
           meta.sb.max_blocks, count_free_blocks(&meta),
           FS_MAX_BLOCKS - count_free_blocks(&meta));
    printf("  files: %d used, %d free\n", used_files, FS_MAX_FILES - used_files);
    fclose(disk);
}

static int parse_two_words(char *s, char *cmd, size_t cmd_size, char *name, size_t name_size)
{
    return sscanf(s, "%31s %31s", cmd, name) == 2 &&
           strlen(cmd) < cmd_size && strlen(name) < name_size;
}

int run_fs(const char *path)
{
    FILE *script = fopen(path, "r");
    char line[MAX_LINE_LEN];
    int line_no = 0;

    if (script == NULL) {
        perror(path);
        return 1;
    }

    printf("=== Simple File System ===\n");
    while (fgets(line, sizeof(line), script) != NULL) {
        char *s;
        char cmd[32] = "";
        char name[FS_NAME_LEN] = "";
        int content_pos = 0;

        line_no++;
        strip_comment(line);
        s = trim(line);
        if (*s == '\0') {
            continue;
        }

        printf("\n> %s\n", s);
        if (strcmp(s, "format") == 0) {
            if (fs_format() != 0) {
                fclose(script);
                return 1;
            }
        } else if (parse_two_words(s, cmd, sizeof(cmd), name, sizeof(name)) &&
                   strcmp(cmd, "create") == 0) {
            fs_create(name);
        } else if (sscanf(s, "%31s %31s %n", cmd, name, &content_pos) >= 2 &&
                   strcmp(cmd, "write") == 0) {
            char *content = trim(s + content_pos);
            fs_write(name, content);
        } else if (parse_two_words(s, cmd, sizeof(cmd), name, sizeof(name)) &&
                   strcmp(cmd, "read") == 0) {
            fs_read(name);
        } else if (parse_two_words(s, cmd, sizeof(cmd), name, sizeof(name)) &&
                   strcmp(cmd, "delete") == 0) {
            fs_delete(name);
        } else if (strcmp(s, "ls") == 0) {
            fs_ls();
        } else if (strcmp(s, "stat") == 0) {
            fs_stat();
        } else {
            fprintf(stderr, "%s:%d: unknown or invalid fs command\n", path, line_no);
            fclose(script);
            return 1;
        }
    }

    fclose(script);
    return 0;
}
