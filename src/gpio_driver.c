#include <linux/init.h>
#include <linux/module.h>
#include <linux/fs.h>
#include <linux/cdev.h>
#include <linux/device.h>
#include <linux/uaccess.h>
#include <linux/mutex.h>
#include <linux/wait.h>
#include <linux/sched/signal.h>

#define DEVICE_NAME "my_gpio"
#define CLASS_NAME  "my_gpio_class"

#define GPIO_IOCTL_BASE 'G'
#define GPIO_IOCTL_SET  _IOW(GPIO_IOCTL_BASE, 0, int)
#define GPIO_IOCTL_GET  _IOR(GPIO_IOCTL_BASE, 1, int)

static dev_t dev_num;
static struct cdev my_cdev;
static struct class *my_class;
static struct device *my_device;

static int gpio_state = 0;
static DEFINE_MUTEX(gpio_lock);

/* event flag + waitqueue for blocking read() */
static int event_flag = 0;
static wait_queue_head_t gpio_wq;

/* ------------ sysfs handlers ------------ */

static ssize_t gpio_show(struct device *dev, struct device_attribute *attr, char *buf)
{
    int val;

    mutex_lock(&gpio_lock);
    val = gpio_state;
    mutex_unlock(&gpio_lock);

    return scnprintf(buf, PAGE_SIZE, "%d\n", val);
}

static ssize_t gpio_store(struct device *dev, struct device_attribute *attr, const char *buf, size_t count)
{
    long val;

    if (kstrtol(buf, 10, &val) < 0)
        return -EINVAL;

    mutex_lock(&gpio_lock);
    gpio_state = (val != 0) ? 1 : 0;
    event_flag = 1;                  /* mark event */
    mutex_unlock(&gpio_lock);

    wake_up_interruptible(&gpio_wq); /* wake any blocking readers */

    pr_info("%s: sysfs set -> %d\n", DEVICE_NAME, gpio_state);
    return count;
}

static DEVICE_ATTR(value, 0644, gpio_show, gpio_store);

/* ------------ file operations ------------ */

static int my_open(struct inode *inode, struct file *file)
{
    pr_info("%s: open\n", DEVICE_NAME);
    return 0;
}

static int my_release(struct inode *inode, struct file *file)
{
    pr_info("%s: release\n", DEVICE_NAME);
    return 0;
}

static ssize_t my_read(struct file *file, char __user *buf, size_t count, loff_t *ppos)
{
    char kbuf[4];
    int len;
    int val;
    int ret;

    /* allow cat to exit after one read */
    if (*ppos > 0)
        return 0;

    /* block until event_flag is set */
    ret = wait_event_interruptible(gpio_wq, event_flag != 0);
    if (ret < 0)
        return ret; /* interrupted by signal */

    mutex_lock(&gpio_lock);
    val = gpio_state;
    event_flag = 0; /* consume event */
    mutex_unlock(&gpio_lock);

    len = scnprintf(kbuf, sizeof(kbuf), "%d\n", val);

    if (len > count)
        return -EINVAL;

    if (copy_to_user(buf, kbuf, len))
        return -EFAULT;

    *ppos += len;
    return len;
}

static ssize_t my_write(struct file *file, const char __user *buf, size_t count, loff_t *ppos)
{
    char kbuf[16];
    long val;

    if (count >= sizeof(kbuf))
        return -EINVAL;

    if (copy_from_user(kbuf, buf, count))
        return -EFAULT;

    kbuf[count] = '\0';

    if (kstrtol(kbuf, 10, &val) < 0)
        return -EINVAL;

    mutex_lock(&gpio_lock);
    gpio_state = (val != 0) ? 1 : 0;
    event_flag = 1;
    mutex_unlock(&gpio_lock);

    wake_up_interruptible(&gpio_wq);

    pr_info("%s: write -> %d\n", DEVICE_NAME, gpio_state);
    return count;
}

static long my_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
    int user_val = 0;

    switch (cmd) {
    case GPIO_IOCTL_SET:
        if (copy_from_user(&user_val, (int __user *)arg, sizeof(int)))
            return -EFAULT;

        mutex_lock(&gpio_lock);
        gpio_state = (user_val != 0) ? 1 : 0;
        event_flag = 1;
        mutex_unlock(&gpio_lock);

        wake_up_interruptible(&gpio_wq);

        pr_info("%s: ioctl set -> %d\n", DEVICE_NAME, gpio_state);
        break;

    case GPIO_IOCTL_GET:
        mutex_lock(&gpio_lock);
        user_val = gpio_state;
        mutex_unlock(&gpio_lock);

        if (copy_to_user((int __user *)arg, &user_val, sizeof(int)))
            return -EFAULT;
        break;

    default:
        return -ENOTTY;
    }

    return 0;
}

static const struct file_operations fops = {
    .owner          = THIS_MODULE,
    .open           = my_open,
    .release        = my_release,
    .read           = my_read,
    .write          = my_write,
    .unlocked_ioctl = my_ioctl,
};

/* ------------ init / exit ------------ */

static int __init gpio_init(void)
{
    int ret;

    init_waitqueue_head(&gpio_wq);

    ret = alloc_chrdev_region(&dev_num, 0, 1, DEVICE_NAME);
    if (ret)
        return ret;

    cdev_init(&my_cdev, &fops);
    my_cdev.owner = THIS_MODULE;

    ret = cdev_add(&my_cdev, dev_num, 1);
    if (ret)
        goto err_unregister;

    my_class = class_create(THIS_MODULE, CLASS_NAME);
    if (IS_ERR(my_class)) {
        ret = PTR_ERR(my_class);
        goto err_cdev;
    }

    my_device = device_create(my_class, NULL, dev_num, NULL, DEVICE_NAME);
    if (IS_ERR(my_device)) {
        ret = PTR_ERR(my_device);
        goto err_class;
    }

    ret = device_create_file(my_device, &dev_attr_value);
    if (ret)
        goto err_device;

    pr_info("gpio_driver loaded: major=%d minor=%d\n",
            MAJOR(dev_num), MINOR(dev_num));
    return 0;

err_device:
    device_destroy(my_class, dev_num);
err_class:
    class_destroy(my_class);
err_cdev:
    cdev_del(&my_cdev);
err_unregister:
    unregister_chrdev_region(dev_num, 1);
    return ret;
}

static void __exit gpio_exit(void)
{
    device_remove_file(my_device, &dev_attr_value);
    device_destroy(my_class, dev_num);
    class_destroy(my_class);
    cdev_del(&my_cdev);
    unregister_chrdev_region(dev_num, 1);
    pr_info("gpio_driver unloaded\n");
}

module_init(gpio_init);
module_exit(gpio_exit);

MODULE_LICENSE("GPL");
MODULE_AUTHOR("Harish S");
MODULE_DESCRIPTION("GPIO-style char driver with sysfs + ioctl + blocking read");
