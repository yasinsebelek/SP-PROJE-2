/*
 * test_unlink_open.c - Demonstrates that an open FD remains readable after unlink()
 * until the final close(), while the directory entry disappears immediately (ENOENT).
 */
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

int main(int argc, char **argv)
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <temp_file_path>\n", argv[0]);
        return 1;
    }

    const char *path = argv[1];
    const char *payload = "open-fd-survives-unlink-payload";
    size_t payload_len = strlen(payload);

    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        perror("open");
        return 1;
    }

    size_t written = 0;
    while (written < payload_len) {
        ssize_t n = write(fd, payload + written, payload_len - written);
        if (n == -1) {
            perror("write");
            close(fd);
            unlink(path);
            return 1;
        }
        written += (size_t)n;
    }

    if (unlink(path) == -1) {
        perror("unlink");
        close(fd);
        return 1;
    }

    /* Verify directory entry is gone while open FD still references inode (st_nlink == 0). */
    struct stat path_st;
    if (stat(path, &path_st) == 0 || errno != ENOENT) {
        fprintf(stderr, "FAIL: directory entry still exists after unlink()\n");
        close(fd);
        return 1;
    }

    struct stat fd_st;
    if (fstat(fd, &fd_st) == -1) {
        perror("fstat");
        close(fd);
        return 1;
    }
    if (fd_st.st_nlink != 0) {
        fprintf(stderr, "FAIL: expected st_nlink == 0, got %lu\n",
                (unsigned long)fd_st.st_nlink);
        close(fd);
        return 1;
    }

    if (lseek(fd, 0, SEEK_SET) == -1) {
        perror("lseek");
        close(fd);
        return 1;
    }

    char buf[128];
    size_t total_read = 0;
    while (total_read < payload_len) {
        ssize_t n = read(fd, buf + total_read, sizeof(buf) - 1 - total_read);
        if (n == -1) {
            perror("read");
            close(fd);
            return 1;
        }
        if (n == 0) {
            break;
        }
        total_read += (size_t)n;
    }
    buf[total_read] = '\0';

    if (total_read != payload_len || strcmp(buf, payload) != 0) {
        fprintf(stderr, "FAIL: read mismatch after unlink() (got '%s')\n", buf);
        close(fd);
        return 1;
    }

    if (close(fd) == -1) {
        perror("close");
        return 1;
    }

    printf("PASS: directory entry removed (ENOENT), open fd still read '%s' (st_nlink=0), released on close()\n",
           buf);
    return 0;
}
