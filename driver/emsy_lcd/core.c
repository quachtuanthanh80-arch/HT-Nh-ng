// SPDX-License-Identifier: GPL-2.0
/*
 * emsy_lcd: HD44780 16x2 LCD (4-bit GPIO) + 4 buttons, bound by device tree.
 * HCMUTE Embedded Systems final project.
 */
#include <linux/debugfs.h>
#include <linux/module.h>
#include <linux/of.h>
#include <linux/platform_device.h>
#include <linux/slab.h>

#include "emsy_lcd.h"
#include "emsy_lcd_priv.h"

#define EMSY_DATA_LINES 4

static int emsy_lcd_probe(struct platform_device *pdev)
{
	struct device *dev = &pdev->dev;
	struct emsy_lcd *p;
	int ret;

	p = devm_kzalloc(dev, sizeof(*p), GFP_KERNEL);
	if (!p)
		return -ENOMEM;
	p->dev = dev;

	p->rs = devm_gpiod_get(dev, "rs", GPIOD_OUT_LOW);
	if (IS_ERR(p->rs))
		return dev_err_probe(dev, PTR_ERR(p->rs), "rs-gpios\n");
	p->en = devm_gpiod_get(dev, "enable", GPIOD_OUT_LOW);
	if (IS_ERR(p->en))
		return dev_err_probe(dev, PTR_ERR(p->en), "enable-gpios\n");
	p->data = devm_gpiod_get_array(dev, "data", GPIOD_OUT_LOW);
	if (IS_ERR(p->data))
		return dev_err_probe(dev, PTR_ERR(p->data), "data-gpios\n");
	p->btns = devm_gpiod_get_array(dev, "button", GPIOD_IN);
	if (IS_ERR(p->btns))
		return dev_err_probe(dev, PTR_ERR(p->btns), "button-gpios\n");
	if (p->data->ndescs != EMSY_DATA_LINES || p->btns->ndescs != EMSY_BTN_COUNT) {
		dev_err(dev, "need %d data-gpios and %d button-gpios, got %u and %u\n",
			EMSY_DATA_LINES, EMSY_BTN_COUNT, p->data->ndescs, p->btns->ndescs);
		return -EINVAL;
	}

	p->dbg_dir = debugfs_create_dir("emsy_lcd", NULL);
	platform_set_drvdata(pdev, p);

	ret = emsy_lcd_setup(p);
	if (ret)
		goto err_dbg;
	ret = emsy_btn_setup(p);
	if (ret)
		goto err_lcd;

	pr_info("emsy_lcd: probed (%u data, %u buttons)\n", p->data->ndescs, p->btns->ndescs);
	return 0;

err_lcd:
	debugfs_remove_recursive(p->dbg_dir);
	emsy_lcd_teardown(p);
	return ret;
err_dbg:
	debugfs_remove_recursive(p->dbg_dir);
	return ret;
}

static void emsy_lcd_remove(struct platform_device *pdev)
{
	struct emsy_lcd *p = platform_get_drvdata(pdev);

	emsy_btn_teardown(p);
	debugfs_remove_recursive(p->dbg_dir);
	emsy_lcd_teardown(p);
}

static const struct of_device_id emsy_lcd_of_match[] = {
	{ .compatible = "hcmute,emsy-lcd" },
	{ }
};
MODULE_DEVICE_TABLE(of, emsy_lcd_of_match);

static struct platform_driver emsy_lcd_driver = {
	.probe = emsy_lcd_probe,
	.remove = emsy_lcd_remove,
	.driver = {
		.name = "emsy_lcd",
		.of_match_table = emsy_lcd_of_match,
	},
};
module_platform_driver(emsy_lcd_driver);

MODULE_DESCRIPTION("HCMUTE EMSY HD44780 16x2 LCD and 4-button driver");
MODULE_AUTHOR("HCMUTE EMSY project group");
MODULE_LICENSE("GPL");
