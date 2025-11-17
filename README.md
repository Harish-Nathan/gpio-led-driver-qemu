# Linux GPIO-Style Character Driver

A minimal Linux kernel module that exposes a simple GPIO-like state through:
- `/dev/my_gpio` (char device: read / write / ioctl)
- `/sys/class/my_gpio_class/my_gpio/value` (sysfs interface)

## 🔧 Features
- Character device registered dynamically
- Read/write/ioctl interface
- Sysfs attribute for control and monitoring
- Mutex-protected access
- Clean initialization and teardown

## 🚀 Build & Run

```bash
cd src
make
sudo insmod gpio_driver.ko
sudo dmesg | tail -n 20
