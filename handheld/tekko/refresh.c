// Non-modesetting measurement. Never request display ownership or touch pixels.
#include <drm/drm.h>
#include <fcntl.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <unistd.h>

static int compare(const void *a, const void *b) {
    return (*(const int *)a > *(const int *)b) - (*(const int *)a < *(const int *)b);
}

int main(int argc, char **argv) {
    if (argc != 2) return 2;
    int fd = open(argv[1], O_RDONLY);
    if (fd < 0) { perror("display"); return 1; }
    alarm(6);
    enum { count = 160 };
    int intervals[count];
    int64_t start = 0, last = 0;
    unsigned first = 0, sequence = 0;
    for (int i=0; i<=count; ++i) {
        union drm_wait_vblank wait = { .request = { .type = _DRM_VBLANK_RELATIVE, .sequence = 1 } };
        if (ioctl(fd, DRM_IOCTL_WAIT_VBLANK, &wait)) { perror("vblank"); return 1; }
        const int64_t now = (int64_t)wait.reply.tval_sec * 1000000 + wait.reply.tval_usec;
        if (i==0) {
            start = now;
            first = wait.reply.sequence;
        } else {
            if (now<=last || sequence==wait.reply.sequence) return 1;
            intervals[i-1] = (int)(now-last);
        }
        last = now;
        sequence = wait.reply.sequence;
    }
    close(fd);
    qsort(intervals,count,sizeof(int),compare);
    printf("display periods %u, samples %d, %.3f Hz, microseconds p50 %d p95 %d p99 %d max %d\n",
        sequence-first, count, (sequence-first)*1e6/(last-start), intervals[79], intervals[151], intervals[158], intervals[159]);
    return 0;
}
