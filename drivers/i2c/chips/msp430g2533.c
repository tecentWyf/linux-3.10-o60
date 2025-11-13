#include <linux/module.h>
#include <linux/kernel.h>
#include <linux/cdev.h>
#include <linux/err.h>
#include <linux/fs.h>
#include <linux/i2c.h>
#include <linux/interrupt.h>
#include <linux/irq.h>
#include <linux/sched.h>
#include <asm/io.h>
#include <asm/uaccess.h>
#include <linux/delay.h>

#include <linux/sys_config.h>	//y
#include <linux/init.h>

#include <linux/kernel.h>
#include <linux/module.h>
#include <linux/slab.h>
#include <linux/init.h>
#include <linux/bcd.h>
#include <linux/i2c.h>
#include <linux/list.h>
#include <linux/rtc.h>
#include <linux/of_gpio.h>

#include <linux/of.h>
#include <linux/of_device.h>
#include <linux/of_irq.h>
#include <linux/interrupt.h>
#include <linux/input.h>

#include <linux/pm.h>

extern void send_sigpower(struct fown_struct *fown, int fd, int band);

#define SOFT_POWERDOWN	1
#define SOFT_DISCHARGE	2
#define SOFT_CHARGE		3
#define SOFT_REBOOT		4
#define PREPARE_UPDATA			5
#define SOFT_DATA_TO_MCU		6

struct msp430g2533_data {
	dev_t dev_no;
	struct cdev *dev;
	struct class *msp430g2533_class;
	struct device *msp430g2533_dev;
	struct i2c_client *client;
	struct fasync_struct *async_queue;
};

extern void(*pm_power_off)(void);

static struct msp430g2533_data *msp430g2533_dev = NULL;

static void msp430g2533_power_off(void)
{
	char buff[1];
	struct i2c_client *client = msp430g2533_dev->client;
	int ret;

	printk(KERN_INFO "%s: powerdown...\n", __func__);
	buff[0] = 1 << 7;		//pd bit
	do {
		ret = i2c_master_send(client, buff, sizeof(buff));
		if (ret != sizeof(buff)) {
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
			msleep(100);
		}
	} while (ret != sizeof(buff));
}

static irqreturn_t msp430g2533_irq(int irq, void *data)
{
    struct msp430g2533_data *dev = data;
	
	printk("msp430g2533_irq1\n");
    if (dev->async_queue)
    {
    	#if 1
    	while(dev->async_queue)
    	{
			struct fown_struct * fown;
			if (dev->async_queue->magic != FASYNC_MAGIC) {
				printk(KERN_ERR "kill_fasync: bad magic number in "
				       "fasync_struct!\n");
				printk("msp430g2533_irq3\n");
				return IRQ_NONE;
			}
			fown = &dev->async_queue->fa_file->f_owner;
			printk("send power off sig fown->signum = %d\n", fown->signum);
			if ((fown->signum == 0))
			{
				printk("msp430g2533_irq2\n");
	    		send_sigpower(fown, dev->async_queue->fa_fd, POLL_IN);
			}
			dev->async_queue = dev->async_queue->fa_next;
			printk("send power off over\n");
    	}
		#else
		{
			printk("msp430g2533_irq2\n");
        	kill_fasync(&dev->async_queue, SIGIO, POLL_IN);
		}
		#endif
		
    }
	return 0;

    return IRQ_HANDLED;
}

static int msp430g2533_i2c_probe(struct i2c_client *client, 
                               const struct i2c_device_id *idp)
{
    int ret = 0;
    int virq;
    struct device *dev;

    msp430g2533_dev->client = client;

    dev = device_create(msp430g2533_dev->msp430g2533_class, NULL, 
                        msp430g2533_dev->dev_no, NULL, "msp430g2533");
    if (IS_ERR(dev)) {
        ret = PTR_ERR(dev);
        return ret;
    }
	
	printk("testyyy_ %s msp430g2533_dev->client->addr = %d     msp430g2533_dev->client->adapter->nr = %d\n", __FUNCTION__, msp430g2533_dev->client->addr, msp430g2533_dev->client->adapter->nr);
	printk("testyyy_ %s msp430g2533_dev->client->irq = %d\n", __FUNCTION__, msp430g2533_dev->client->irq);
	printk("testyyy_ %s msp430g2533_dev->client->name = %s\n", __FUNCTION__, msp430g2533_dev->client->name);

	virq = gpio_to_irq(GPIOI(18));	//视具体io口定
	if(IS_ERR_VALUE(virq))
	{		
		printk("testyyyyyy_%s %s %d gpio_to_irq err\n", __FILE__, __FUNCTION__, __LINE__);
        goto out;
	}
	ret = request_irq(virq, msp430g2533_irq, IRQF_TRIGGER_RISING, client->name, msp430g2533_dev);	//上升触发
	if(ret < 0)
	{		
		printk("request_irq err\n");
        goto out;
	}

    return ret;

out:
    device_destroy(msp430g2533_dev->msp430g2533_class, msp430g2533_dev->dev_no);
    return ret;
}

static int msp430g2533_i2c_remove(struct i2c_client *client)
{
	return 0;
}

static const struct i2c_device_id msp430g2533_i2c_id[] = {
	{ "msp430g2533", 0 },
	{ }
};
MODULE_DEVICE_TABLE(i2c, msp430g2533_i2c_id);

static struct i2c_driver msp430g2533_i2c_driver = {
	.driver = {
		.name = "msp430g2533",
	},
	.probe = msp430g2533_i2c_probe,
	.remove = msp430g2533_i2c_remove,
	.id_table = msp430g2533_i2c_id,
};

static int msp430g2533_open(struct inode *inode, struct file *file)
{
	file->private_data = msp430g2533_dev;

	return 0;
}

static ssize_t msp430g2533_read(struct file *file, char __user *buff, 
                              size_t count, loff_t *offp)
{
	int ret;
	struct msp430g2533_data *dev = file->private_data;
	struct i2c_client *client = dev->client;
	u_int8_t i2c_buff[count];
    #if 0
	i2c_buff[0] = 0;
	ret = i2c_master_send(client, i2c_buff, 1);
	if (ret != 1) {
		dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		return -EIO;
	}
    #endif
	ret = i2c_master_recv(client, i2c_buff, sizeof(i2c_buff));
	if (ret < 0) {
		//dev_err(&client->dev, "%s: i2c_master_recv failed!\n", __func__);
		return -EIO;
	}

    if (copy_to_user(buff, i2c_buff, sizeof(i2c_buff))) {
        ret = -EFAULT;
        printk(KERN_ERR "msp430g2533: copy_to_user failed of read()!\n");
        goto out;
    }

	ret = sizeof(i2c_buff);
out:	
    return ret;
}
							  
static unchar hex_value(unchar value) 
{
	return ( ((value & 0x7f) >= 'A') ? (value - 7) : value) & 0x0f;
}

static void transform(unchar* dest, unchar* source, int pair) 
{
	while (pair) 
	{
		pair--;
		*dest = (hex_value(*source++) << 4);
		*dest++ += hex_value(*source++);
	}
}
static unchar updata_mcu = 0;
static long msp430g2533_ioctl(struct file *file, unsigned int cmd, unsigned long arg)
{
	u_int8_t buff[1];
	u_int8_t version_buff[1];
	int ret = 0;
    struct msp430g2533_data *dev = file->private_data;
	struct i2c_client *client = dev->client;
	
    struct file *fp;
    mm_segment_t fs;
	struct inode *inode1;
	int sizes;
    loff_t pos;
	unchar* get_data;
	unchar* get_data_transform;
	//int i;
	//struct stat data_buff;
	//long data_number;

	switch(cmd) {
	case SOFT_POWERDOWN:
		printk(KERN_INFO "%s: powerdown...\n", __func__);
		buff[0] = 1 << 7;		//pd bit
		ret = i2c_master_send(client, buff, sizeof(buff));
		if (ret != sizeof(buff)) {
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		}
        break;
	case SOFT_DISCHARGE:
		printk(KERN_INFO "%s: discharge...\n", __func__);
		buff[0] = 1 << 6;		//set charge  bit to 1: discharge
		ret = i2c_master_send(client, buff, sizeof(buff));
		if (ret != sizeof(buff)) {
			ret = -EIO;
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		}
		break;
	case SOFT_CHARGE:
		printk(KERN_INFO "%s: charge...\n", __func__);
		buff[0] = 0;    		//set charge  bit to 0: charge
		ret = i2c_master_send(client, buff, sizeof(buff));
		if (ret != sizeof(buff)) {
			ret = -EIO;
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		}
		break;
	case SOFT_REBOOT:
		printk(KERN_INFO "%s: reboot...\n", __func__);
		buff[0] = 1 << 4;    		//set reboot bit
		ret = i2c_master_send(client, buff, sizeof(buff));
		if (ret != sizeof(buff)) {
			ret = -EIO;
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		}
		break;	
	case PREPARE_UPDATA:
		printk(KERN_INFO "%s: get_updata_version...\n", __func__);
		buff[0] = 1 << 1; 
		ret = i2c_master_send(client, buff, sizeof(buff));
		if (ret != sizeof(buff)) {
			ret = -EIO;
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		}
		//mdelay(1000);
		ret = i2c_master_recv(client, version_buff, sizeof(version_buff));
		if (ret != sizeof(version_buff)) 
		{
			dev_err(&client->dev, "%s: i2c_master_recv() failed, ret=%d\n", __func__, ret);
		}
		if(version_buff[0] == 0x55)
		{
			printk(KERN_INFO "%s: current mcu run APP_A\n", __func__);
			updata_mcu = 1;
		}
		else if(version_buff[0] == 0xaa)
		{
			printk(KERN_INFO "%s: current mcu run APP_B\n", __func__);
			updata_mcu = 2;
		}
		else
		{
			updata_mcu = 0;
			printk(KERN_INFO "%s: get_updata_version err\n", __func__);
			return -1;
		}
		printk(KERN_INFO "%s: prepare updata...\n", __func__);
		buff[0] = 1 << 2;    		
		ret = i2c_master_send(client, buff, sizeof(buff));
		if (ret != sizeof(buff)) {
			ret = -EIO;
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		}
		break;	
	case SOFT_DATA_TO_MCU:
		printk(KERN_INFO "%s: data to mcu...\n", __func__);
    	if(updata_mcu == 1)
    	{
    		printk(KERN_INFO "%s: updata app_b to mcu\n", __func__);
			//fp = filp_open("/mnt/usb/APP_B.txt", O_RDWR, 0);
    		fp = filp_open("/update/APP_B.txt", O_RDWR, 0);
    	}
		else if(updata_mcu == 2)
		{
			printk(KERN_INFO "%s: updata app_a to mcu\n", __func__);
			//fp = filp_open("/mnt/usb/APP_A.txt", O_RDWR, 0);
    		fp = filp_open("/update/APP_A.txt", O_RDWR, 0);
		}
		else
		{
			printk(KERN_INFO "%s: updata app to mcu err\n", __func__);
			return -1;
		}
    	if (IS_ERR(fp)) {
        	printk("open file error\n");
        	return -1;
    	}
		fs = get_fs();
		set_fs(KERNEL_DS);
		
		inode1 = fp->f_path.dentry->d_inode;
		sizes = (inode1->i_size);				//取出升级文件大小
		printk("sizes = %d\n",sizes);
		
		get_data = kzalloc((sizeof(unchar) * sizes), GFP_KERNEL);					//存放升级数据
		get_data_transform = kzalloc(((sizeof(unchar) * sizes) / 2), GFP_KERNEL);	//存放转换后的数据
		
		pos = 0;	//设置从文件的哪个位置开始读写
    	vfs_read(fp, get_data, (sizeof(unchar) * sizes), &pos);
		transform(get_data_transform, get_data, (sizes/2));			//将升级数据转换为16进制
/*
		for(i=0; i<(sizes/2); i++)
		{
			printk("get_data_transform[%d] = %x\n", i, get_data_transform[i]);
		}
*/		
		ret = i2c_master_send(client, get_data_transform, ((sizeof(unchar) * sizes) / 2));
		if (ret != ((sizeof(unchar) * sizes) / 2)) {
			ret = -EIO;
			dev_err(&client->dev, "%s: i2c_master_send failed!\n", __func__);
		}
		
		filp_close(fp, NULL);
    	set_fs(fs);
		kfree(get_data);
		kfree(get_data_transform);
		break;	
	default:
		printk(KERN_ERR "command is not valid!\n");
		ret = -EINVAL;
		break;
	}

    return ret;
}

static int msp430g2533_fasync(int fd, struct file *file, int mode)
{
    struct msp430g2533_data *dev = file->private_data;

    return fasync_helper(fd, file, mode, &dev->async_queue);
}

static int msp430g2533_release(struct inode *inode, struct file *file)
{
	file->private_data = NULL;

    return 0;
}

static struct file_operations msp430g2533_fops = {
    .owner = THIS_MODULE,
    .open = msp430g2533_open,
    .read = msp430g2533_read,
    .unlocked_ioctl = msp430g2533_ioctl,
    .release = msp430g2533_release,
	.fasync = msp430g2533_fasync 
};

static int __init msp430g2533_init(void)
{
    int ret;

    msp430g2533_dev = kzalloc(sizeof(struct msp430g2533_data), GFP_KERNEL);
    if (!msp430g2533_dev) {
        printk(KERN_ERR "%s: kzalloc failed!\n", __func__);
        return -ENOMEM;
    }

    ret = alloc_chrdev_region(&msp430g2533_dev->dev_no, 0, 1, "msp430g2533");
    if (ret) {
        printk(KERN_ERR "%s: alloc_chrdev_region falied!\n", __func__);
        goto out;
    }

    msp430g2533_dev->dev = cdev_alloc();
    if (NULL == msp430g2533_dev->dev) {
        printk(KERN_ERR "msp430g2533 cdev_alloc failed!\n");
        ret = -ENODEV;
        goto out;
    }

    cdev_init(msp430g2533_dev->dev, &msp430g2533_fops);
    msp430g2533_dev->dev->owner = THIS_MODULE;
    msp430g2533_dev->dev->ops = &msp430g2533_fops;

    ret = cdev_add(msp430g2533_dev->dev, msp430g2533_dev->dev_no, 1);
    if (ret) {
        printk(KERN_ERR "msp430g2533_mcu cdev_add failed!\n");
        goto out2;
    }

    msp430g2533_dev->msp430g2533_class = class_create(THIS_MODULE, "msp430g2533_class");
    if (IS_ERR(msp430g2533_dev->msp430g2533_class)) {
        ret = PTR_ERR(msp430g2533_dev->msp430g2533_class);
        goto out3;
    }

	ret = i2c_add_driver(&msp430g2533_i2c_driver);
    if (ret == 0) {
		pm_power_off = msp430g2533_power_off;
        return 0;
    }

    class_destroy(msp430g2533_dev->msp430g2533_class);
out3:
    cdev_del(msp430g2533_dev->dev);
out2:
    unregister_chrdev_region(msp430g2533_dev->dev_no, 1);
out:
    kfree(msp430g2533_dev);

    return ret;
}

static void __exit msp430g2533_exit(void)
{
    device_destroy(msp430g2533_dev->msp430g2533_class, msp430g2533_dev->dev_no);
    class_destroy(msp430g2533_dev->msp430g2533_class);
    cdev_del(msp430g2533_dev->dev);  
    unregister_chrdev_region(msp430g2533_dev->dev_no, 1);
    kfree(msp430g2533_dev);

	i2c_del_driver(&msp430g2533_i2c_driver);
}

MODULE_DESCRIPTION("MCU msp430g2533 DRIVER");
MODULE_AUTHOR("Yangkunpu");
MODULE_LICENSE("GPL");

module_init(msp430g2533_init);
module_exit(msp430g2533_exit);

