// Explicit one-shot transmit companion for tcu_rx_demux_macos.
// It sends one framed TCU console command or an explicit TCU transport reset.
#include <errno.h>
#include <stdbool.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static int configure_115200(int fd) {
    struct termios t;
    if (tcgetattr(fd, &t) != 0) return -1;
    cfmakeraw(&t);
    if (cfsetispeed(&t, B115200) != 0 || cfsetospeed(&t, B115200) != 0) return -1;
    t.c_cflag |= CLOCAL | CREAD;
    t.c_cflag &= ~(PARENB | CSTOPB | CRTS_IFLOW | CCTS_OFLOW);
    t.c_cflag = (t.c_cflag & ~CSIZE) | CS8;
    return tcsetattr(fd, TCSANOW, &t);
}

static int write_all(int fd, const unsigned char *data, size_t length) {
    while (length != 0) {
        ssize_t n = write(fd, data, length);
        if (n < 0) return -1;
        data += n;
        length -= (size_t)n;
    }
    return 0;
}

int main(int argc, char **argv) {
    if (argc != 3 && argc != 4) {
        fprintf(stderr, "Usage: %s DEVICE reset\n", argv[0]);
        fprintf(stderr, "       %s DEVICE TCU_TAG_HEX COMMAND\n", argv[0]);
        return 2;
    }
    bool reset = argc == 3;
    long tag = 0;
    if (reset && strcmp(argv[2], "reset") != 0) {
        fprintf(stderr, "The three-argument form requires reset\n");
        return 2;
    }
    if (!reset) {
        char *end = NULL;
        tag = strtol(argv[2], &end, 16);
        if (*argv[2] == '\0' || *end != '\0' || tag < 0xe1 || tag > 0xf0) {
            fprintf(stderr, "TCU_TAG_HEX must be e1 through f0\n");
            return 2;
        }
    }
    int serial = open(argv[1], O_WRONLY | O_NOCTTY);
    if (serial < 0) { perror(argv[1]); return 1; }
    if (configure_115200(serial) != 0) { perror("configure serial"); close(serial); return 1; }
    if (reset) {
        const unsigned char sequence[] = {0x00, 0xff, 0xfd};
        if (write_all(serial, sequence, sizeof(sequence)) != 0) { perror("write reset"); close(serial); return 1; }
        if (tcdrain(serial) != 0) { perror("drain"); close(serial); return 1; }
        close(serial);
        return 0;
    }
    unsigned char selector[] = {0xff, (unsigned char)tag};
    if (write_all(serial, selector, sizeof(selector)) != 0) { perror("write selector"); close(serial); return 1; }
    const unsigned char *command = (const unsigned char *)argv[3];
    for (size_t i = 0; command[i] != '\0'; ++i) {
        unsigned char out[] = {command[i], command[i]};
        size_t length = command[i] == 0xff ? 2 : 1;
        if (write_all(serial, out, length) != 0) { perror("write command"); close(serial); return 1; }
    }
    if (tcdrain(serial) != 0) { perror("drain"); close(serial); return 1; }
    close(serial);
    return 0;
}
