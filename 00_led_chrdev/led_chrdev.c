#include <linux/kernel.h>
#include <linux/init.h>
#include <linux/module.h>
#include <linux/cdev.h>
#include <linux/fs.h>
#include <linux/device.h>
#include <linux/io.h>
#include <linux/kdev_t.h>
#include <linux/uaccess.h>
#include <linux/err.h>
#include <linux/errno.h>


#define DEV_CNT        1
#define GPIO0_BASE   0xFD8A0000
#define GPIO_SWPORT_DR_H_OFFSET     0x0004
#define GPIO_SWPORT_DDR_H_OFFSET    0x000C
#define GPIO0_DR_H   (GPIO0_BASE + GPIO_SWPORT_DR_H_OFFSET)
#define GPIO0_DDR_H  (GPIO0_BASE + GPIO_SWPORT_DDR_H_OFFSET)
#define DEV_NAME       "led_chrdev"
#define DEV_CLASS_NAME "led_chrdev_class"

static int led_chrdev_open(struct inode *inode, struct file *filp);
static int led_chrdev_release(struct inode *inode, struct file *filp);
static ssize_t led_chrdev_write(struct file *filp, const char __user *buf, size_t count, loff_t *ppos);
static ssize_t led_chrdev_read(struct file *filp, char __user *buf, size_t count, loff_t *ppos);

struct led_chrdev {
    struct cdev dev;
    unsigned int __iomem *va_dr;
    unsigned int __iomem *va_ddr;
    unsigned int led_pin;
};
static struct file_operations led_chrdev_fops = {
    .owner = THIS_MODULE,
    .open = led_chrdev_open,
    .release = led_chrdev_release,
    .write = led_chrdev_write,
    .read = led_chrdev_read
};
static struct led_chrdev led_chrdevs[DEV_CNT] = {
    {.led_pin = 11}
};
static dev_t devno;
static struct class *led_chrdev_class;


static __init int led_chrdev_init(void){
    unsigned int val;
    int ret = 0;
    int i = 0;
    dev_t cur_devno;
    struct device *device;
    
    printk("led_chrdev init (GPIO0_D3)\n");
    
    led_chrdevs[0].va_dr  = ioremap(GPIO0_DR_H, 4);
    if(!led_chrdevs[0].va_dr){
        printk(KERN_ERR "led_chrdev: failed to map GPIO0_DR_H\n");
        return -ENOMEM;
    }

    led_chrdevs[0].va_ddr = ioremap(GPIO0_DDR_H, 4);
    if(!led_chrdevs[0].va_ddr){
        printk(KERN_ERR "led_chrdev: failed to map GPIO0_DDR_H\n");
        ret = -ENOMEM;
        goto err_unmap_dr;
    }

    val = ioread32(led_chrdevs[0].va_ddr);
    val |= ((unsigned int)0x1 << (led_chrdevs[0].led_pin + 16));
    val |= ((unsigned int)0x1 << (led_chrdevs[0].led_pin));
    iowrite32(val, led_chrdevs[0].va_ddr);
    val = ioread32(led_chrdevs[0].va_dr);
    val |= ((unsigned int)0x1 << (led_chrdevs[0].led_pin + 16));
    val |= ((unsigned int)0x1 << (led_chrdevs[0].led_pin));
    iowrite32(val, led_chrdevs[0].va_dr);
    
    ret = alloc_chrdev_region(&devno, 0, DEV_CNT, DEV_NAME);
    if(ret < 0){
        printk(KERN_ERR "led_chrdev: alloc_chrdev_region failed: %d\n", ret);
        goto err_unmap_ddr;
    }

    led_chrdev_class = class_create(THIS_MODULE, DEV_CLASS_NAME);
    if(IS_ERR(led_chrdev_class)){
        ret = PTR_ERR(led_chrdev_class);
        printk(KERN_ERR "led_chrdev: class_create failed: %d\n", ret);
        goto err_unregister_devno;
    }

    for(; i < DEV_CNT; i++){
        cdev_init(&led_chrdevs[i].dev, &led_chrdev_fops);
        led_chrdevs[i].dev.owner = THIS_MODULE;
        cur_devno = MKDEV(MAJOR(devno), MINOR(devno) + i);
        
        ret = cdev_add(&led_chrdevs[i].dev, cur_devno, 1);
        if(ret < 0){
            printk(KERN_ERR "led_chrdev: cdev_add failed for device %d: %d\n", i, ret);
            goto err_devices;
        }
        
        device = device_create(led_chrdev_class, NULL, cur_devno, NULL, DEV_NAME "%d", i);
        if(IS_ERR(device)){
            ret = PTR_ERR(device);
            printk(KERN_ERR "led_chrdev: device_create failed for device %d: %d\n", i, ret);
            goto err_current_cdev;
        }
    }
    return 0;

err_current_cdev:
    cdev_del(&led_chrdevs[i].dev);
err_devices:
    while (i > 0) {
        --i;
        cur_devno = MKDEV(MAJOR(devno), MINOR(devno) + i);
        device_destroy(led_chrdev_class, cur_devno);
        cdev_del(&led_chrdevs[i].dev);
    }
    class_destroy(led_chrdev_class);
err_unregister_devno:
    unregister_chrdev_region(devno, DEV_CNT);
err_unmap_ddr:
    iounmap(led_chrdevs[0].va_ddr);
err_unmap_dr:
    iounmap(led_chrdevs[0].va_dr);
    return ret;
}
module_init(led_chrdev_init);


static __exit void led_chrdev_exit(void){
    int i;
    dev_t cur_devno;
    printk("led_chrdev exit (GPIO0_D3)\n");

    for (i = 0; i < DEV_CNT; i++) {
        cur_devno = MKDEV(MAJOR(devno), MINOR(devno) + i);
        device_destroy(led_chrdev_class, cur_devno);
        cdev_del(&led_chrdevs[i].dev);
    }

    unregister_chrdev_region(devno, DEV_CNT);
    class_destroy(led_chrdev_class);

    for (i = 0; i < DEV_CNT; i++) {
        iounmap(led_chrdevs[i].va_dr);
        iounmap(led_chrdevs[i].va_ddr);
    }
}
module_exit(led_chrdev_exit);


static int led_chrdev_open(struct inode *inode, struct file *filp){
    struct led_chrdev *led_cdev = container_of(inode->i_cdev, struct led_chrdev, dev);
    filp->private_data = led_cdev;

    printk("led_chrdev open\n");

    return 0;
}


static int led_chrdev_release(struct inode *inode, struct file *filp){
    printk("led_chrdev release\n");
    return 0;
}


static ssize_t led_chrdev_write(struct file *filp, const char __user *buf, size_t count, loff_t *ppos){
    unsigned int val;
    char cmd;
    int ret;
    struct led_chrdev *led_cdev = filp->private_data;

    printk("led_chrdev write\n");

    if(count == 0)
        return 0;

    ret = get_user(cmd, buf);
    if(ret)
        return ret;

    val = ioread32(led_cdev->va_dr);

    val |= 1U << (led_cdev->led_pin + 16);

    if(cmd == '0'){
        val &= ~(1U << led_cdev->led_pin);
    }else{
        val |= 1U << led_cdev->led_pin;
    }

    iowrite32(val, led_cdev->va_dr);

    return count;
}

static ssize_t led_chrdev_read(struct file *filp, char __user *buf, size_t count, loff_t *ppos){
    return 0;
}


MODULE_LICENSE("GPL");