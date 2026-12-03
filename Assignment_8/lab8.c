#include <linux/init.h>
#include <linux/module.h>
#include <linux/miscdevice.h>
#include <linux/jiffies.h>
#include <linux/fs.h>
#include <linux/sched.h>
#include <linux/uaccess.h>

MODULE_LICENSE("Dual BSD/GPL");

static unsigned long open_jiffies;
static char message_buffer[128];
static int message_len = -1;

static int lab8_open(struct inode *inode, struct file *file) {
    open_jiffies = jiffies;
    message_len = -1;
    return 0;
}

static int lab8_release(struct inode *inode, struct file *file) {
    return 0;
}

static ssize_t lab8_read(struct file *file, char __user *buf, size_t count, loff_t *ppos) {
    size_t remaining, to_copy;

    if (message_len < 0) {
        unsigned long elapsed_ms = (jiffies - open_jiffies) * 1000 / HZ;
        message_len = snprintf(message_buffer, sizeof(message_buffer), "%lu\n%d\n", elapsed_ms, current->pid);
    }
    if (*ppos >= message_len) return 0;

    remaining = message_len - *ppos;
    to_copy = min(count, remaining);

    
    if (copy_to_user(buf, message_buffer + *ppos, to_copy)) return -EFAULT;

    *ppos += to_copy;

    return to_copy;
}

static const struct file_operations lab8_fops = {
    .owner = THIS_MODULE,
    .open = lab8_open,
    .release = lab8_release,
    .read = lab8_read,
};

static struct miscdevice lab8_misc = {
    .minor = MISC_DYNAMIC_MINOR,
    .name = "lab8",
    .fops = &lab8_fops,
    .mode = 0666,
};

static int __init lab8_init(void) {
    return misc_register(&lab8_misc);
}

static void __exit lab8_exit(void) {
    misc_deregister(&lab8_misc);
}

module_init(lab8_init);
module_exit(lab8_exit);