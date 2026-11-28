#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>

#define DEVICE_PATH "/dev/led_chrdev0"
#define INTERVAL_SECONDS 5

int main(void)
{
    int fd;
    char cmd = '0';
    ssize_t ret;

    fd = open(DEVICE_PATH, O_WRONLY);
    if (fd < 0) {
        perror("open " DEVICE_PATH);
        return 1;
    }

    printf("Blinking LED every %d seconds. Press Ctrl+C to stop.\n",
           INTERVAL_SECONDS);

    while (1) {
        /* The driver expects ASCII '0' (on) or '1' (off). */
        ret = write(fd, &cmd, 1);
        if (ret != 1) {
            if (ret < 0)
                perror("write");
            else
                fprintf(stderr, "write: expected 1 byte, wrote %zd\n", ret);
            close(fd);
            return 1;
        }

        printf("LED %s\n", cmd == '0' ? "ON" : "OFF");
        sleep(INTERVAL_SECONDS);
        cmd = (cmd == '0') ? '1' : '0';
    }
}
