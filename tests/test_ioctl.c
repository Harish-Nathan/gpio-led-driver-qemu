#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/ioctl.h>

#define GPIO_IOCTL_BASE 'G'
#define GPIO_IOCTL_SET  _IOW(GPIO_IOCTL_BASE, 0, int)
#define GPIO_IOCTL_GET  _IOR(GPIO_IOCTL_BASE, 1, int)

int main(int argc, char **argv)
{
    int fd, val = 0;

    fd = open("/dev/my_gpio", O_RDWR);
    if (fd < 0) {
        perror("open");
        return 1;
    }

    if (argc >= 2) {
        val = atoi(argv[1]);
        if (ioctl(fd, GPIO_IOCTL_SET, &val) < 0) {
            perror("ioctl set");
            close(fd);
            return 1;
        }
        printf("set via ioctl -> %d\n", val);
    }

    if (ioctl(fd, GPIO_IOCTL_GET, &val) < 0) {
        perror("ioctl get");
        close(fd);
        return 1;
    }

    printf("get via ioctl -> %d\n", val);

    close(fd);
    return 0;
}
