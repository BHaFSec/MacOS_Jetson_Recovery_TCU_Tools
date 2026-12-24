// Read-only decoder for NVIDIA Tegra Combined UART (TCU) output.
// It deliberately opens the USB serial device O_RDONLY and has no TX path.
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <termios.h>
#include <time.h>
#include <unistd.h>

static volatile sig_atomic_t stop;

static void on_signal(int unused) { (void)unused; stop = 1; }

static void usage(const char *program) {
    fprintf(stderr, "Usage: %s DEVICE OUTPUT_DIR\n", program);
}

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

static int open_log(const char *dir, unsigned tag) {
    char path[1024];
    int written = snprintf(path, sizeof(path), "%s/channel_%02X.log", dir, tag);
    if (written < 0 || (size_t)written >= sizeof(path)) return -1;
    return open(path, O_WRONLY | O_CREAT | O_APPEND, 0600);
}

static void write_all(int fd, const unsigned char *data, size_t length) {
    while (length != 0) {
        ssize_t n = write(fd, data, length);
        if (n <= 0) return;
        data += n;
        length -= (size_t)n;
    }
}

static void announce(unsigned tag) {
    char label[16];
    int n = snprintf(label, sizeof(label), "\n[%02X] ", tag);
    if (n > 0) write_all(STDOUT_FILENO, (const unsigned char *)label, (size_t)n);
}

int main(int argc, char **argv) {
    if (argc != 3) {
        usage(argv[0]);
        return 2;
    }
    const char *device = argv[1];
    const char *output_dir = argv[2];
    if (mkdir(output_dir, 0700) != 0 && errno != EEXIST) {
        perror(output_dir);
        return 1;
    }
    char raw_path[1024];
    int raw_name = snprintf(raw_path, sizeof(raw_path), "%s/raw_tcu.bin", output_dir);
    if (raw_name < 0 || (size_t)raw_name >= sizeof(raw_path)) return 1;
    int raw = open(raw_path, O_WRONLY | O_CREAT | O_APPEND, 0600);
    if (raw < 0) { perror(raw_path); return 1; }
    signal(SIGINT, on_signal);
    signal(SIGTERM, on_signal);
    unsigned current_tag = 0xe9;
    bool escaped = false;
    int log = -1;
    fprintf(stderr, "Passive TCU capture: %s -> %s (read-only)\n", device, output_dir);
    while (!stop) {
        int serial = open(device, O_RDONLY | O_NOCTTY);
        if (serial < 0) {
            perror(device);
            sleep(1);
            continue;
        }
        if (configure_115200(serial) != 0) {
            perror("configure serial");
            close(serial);
            sleep(1);
            continue;
        }
        unsigned char buffer[4096];
        for (;;) {
            ssize_t count = read(serial, buffer, sizeof(buffer));
            if (count <= 0) break;
            write_all(raw, buffer, (size_t)count);
            for (ssize_t i = 0; i < count; ++i) {
                unsigned char byte = buffer[i];
                if (!escaped && byte == 0xff) { escaped = true; continue; }
                if (escaped) {
                    escaped = false;
                    if (byte == 0xff) byte = 0xff;
                    else if (byte == 0xfd) { current_tag = 0xe9; if (log >= 0) { close(log); log = -1; } continue; }
                    else if (byte >= 0xe1 && byte <= 0xf0) { current_tag = byte; if (log >= 0) { close(log); log = -1; } announce(current_tag); continue; }
                    else continue;
                }
                if (log < 0) log = open_log(output_dir, current_tag);
                if (log >= 0) write_all(log, &byte, 1);
                write_all(STDOUT_FILENO, &byte, 1);
            }
        }
        if (log >= 0) { close(log); log = -1; }
        close(serial);
        if (!stop) sleep(1);
    }
    close(raw);
    return 0;
}
