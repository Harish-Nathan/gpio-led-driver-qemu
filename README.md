# Linux GPIO Character Device Driver (Sysfs + IOCTL)

A simple Linux kernel character driver exposing a GPIO-style boolean state (`0`/`1`) to user space via:
- `/dev/my_gpio`
- `/sys/class/my_gpio_class/my_gpio/value`

This demonstrates secure kernel ↔ user communication and synchronized shared state handling.

---

## Features
- Dynamic major/minor allocation for char device
- Sysfs attribute for direct state control
- Implements `open`, `read`, `write`, `unlocked_ioctl`, `release`
- Mutex-based thread-safe access
- Safe user memory handling (`copy_to_user`, `copy_from_user`)
- Clean teardown with removal of device and class nodes

---

## Project Structure
```

linux-gpio-driver/
│
├── src/
│   ├── gpio_driver.c
│   └── Makefile
│
├── tests/
│   └── test_ioctl.c
│
└── README.md

````

---

## Build & Load Module
```bash
cd src                      # Enter module source
make                        # Build gpio_driver.ko
sudo insmod gpio_driver.ko  # Insert into kernel
dmesg | tail -n 20          # Verify registration + sysfs creation
````

---

## User Interaction Options

### Sysfs Interface

```bash
cat /sys/class/my_gpio_class/my_gpio/value                     # Read current state
echo 1 | sudo tee /sys/class/my_gpio_class/my_gpio/value       # Write new state
```

### Character Device Interface

```bash
sudo cat /dev/my_gpio        # Read value via /dev
echo 0 | sudo tee /dev/my_gpio  # Write value via /dev
```

### IOCTL Interface

```bash
cd tests
gcc test_ioctl.c -o test_gpio
sudo ./test_gpio 1     # Set value using ioctl
sudo ./test_gpio       # Read value using ioctl
```

---

## Unload Module & Cleanup

```bash
cd src
sudo rmmod gpio_driver  # Remove driver
dmesg | tail -n 20      # Confirm cleanup success
```

---

## What This Demonstrates

* Kernel driver lifecycle (probe → user ops → cleanup)
* Controlled data passage using `copy_to_user()` /`copy_from_user()`
* Robust multi-access handling using mutexes
* System integration using sysfs and /dev namespace

---

## Planned Enhancements

* ARM cross-compile + test on QEMU/Raspberry Pi
* Interrupt-driven GPIO events
* `poll()`/`select()` for async operations

---

## Author

**Harish S**

Embedded Linux & Device Drivers Engineer

📩 Email: [harishnathan024@gmail.com](mailto:harishnathan024@gmail.com)
 
🔗 LinkedIn: [https://www.linkedin.com/in/harish-nathan](https://www.linkedin.com/in/harish-s-embedded/)

