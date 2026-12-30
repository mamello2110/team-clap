/* 윈도우 디스크 안의 파일이 실제로 놓인 자리를 알아내서 dm-linear 표로 출력합니다.
 *
 *     sonogon-map <파일> <파티션을 가리키는 loop 장치>
 *
 * 리눅스는 NTFS를 읽기 전용으로만 붙이고, 저장은 미리 자리를 잡아 둔 이 파일의 자리에만 합니다.
 * 그러면 NTFS의 관리 정보를 전혀 건드리지 않습니다. 자리가 조금이라도 이상하면 아무것도 출력하지 않고 실패합니다.
 */
#define _GNU_SOURCE
#include <fcntl.h>
#include <linux/fiemap.h>
#include <linux/fs.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <unistd.h>

#define BLOCK 4096
#define COUNT 256

static int fail(const char *why)
{
    fprintf(stderr, "sonogon-map: %s\n", why);
    return 1;
}

static char *text;
static size_t used, room;

static int add(const char *line)
{
    size_t n = strlen(line);
    if (used + n + 1 > room) {
        room = (used + n + 1) * 2;
        text = realloc(text, room);
        if (!text)
            return -1;
    }
    memcpy(text + used, line, n + 1);
    used += n;
    return 0;
}

/* 파일로 읽은 내용과 디스크 자리에서 읽은 내용이 같은지 */
static int same(int file, int disk, off_t in_file, off_t on_disk)
{
    static char a[BLOCK], b[BLOCK];
    return pread(file, a, BLOCK, in_file) == BLOCK && pread(disk, b, BLOCK, on_disk) == BLOCK && !memcmp(a, b, BLOCK);
}

int main(int argc, char **argv)
{
    if (argc != 3)
        return fail("사용법: sonogon-map 파일 장치");
    int file = open(argv[1], O_RDONLY), disk = open(argv[2], O_RDONLY);
    if (file < 0 || disk < 0)
        return fail("열 수 없음");
    struct stat st;
    unsigned long long disk_size;
    if (fstat(file, &st) || st.st_size < BLOCK || st.st_size % BLOCK || ioctl(disk, BLKGETSIZE64, &disk_size))
        return fail("크기가 이상함");

    struct fiemap *map = calloc(1, sizeof *map + COUNT * sizeof(struct fiemap_extent));
    unsigned long long at = 0, size = st.st_size;
    if (!map)
        return fail("메모리 부족");
    while (at < size) {
        memset(map, 0, sizeof *map);
        map->fm_start = at;
        map->fm_length = size - at;
        map->fm_extent_count = COUNT;
        if (ioctl(file, FS_IOC_FIEMAP, map) || !map->fm_mapped_extents)
            return fail("자리를 알 수 없음");
        for (unsigned i = 0; i < map->fm_mapped_extents && at < size; i++) {
            struct fiemap_extent *e = &map->fm_extents[i];
            unsigned long long len = e->fe_length;
            if (e->fe_logical != at)
                return fail("중간에 빈 곳이 있음");
            if (e->fe_flags & ~(FIEMAP_EXTENT_LAST | FIEMAP_EXTENT_MERGED))
                return fail("압축, 암호화되었거나 아직 자리가 정해지지 않은 곳이 있음");
            if (at + len > size)
                len = size - at;
            if (!len || len % BLOCK || e->fe_physical % 512 || e->fe_physical + len > disk_size)
                return fail("자리가 이상함");
            if (!same(file, disk, at, e->fe_physical) || !same(file, disk, at + len - BLOCK, e->fe_physical + len - BLOCK))
                return fail("파일 내용과 디스크 내용이 다름");
            char line[256];
            snprintf(line, sizeof line, "%llu %llu linear %s %llu\n", at / 512, len / 512, argv[2], (unsigned long long)e->fe_physical / 512);
            if (add(line))
                return fail("메모리 부족");
            at += len;
        }
    }
    fputs(text, stdout);
    return fflush(stdout) ? 1 : 0;
}
