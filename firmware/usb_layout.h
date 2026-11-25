#ifndef LWC_USB_LAYOUT_H
#define LWC_USB_LAYOUT_H

/* Keep the panel at 1. When LED-Wiz is present it must be interface 0
 * for legacy clients (including LEDSpicer). The configurator remains
 * interface 0 in input-only mode. No new report IDs are introduced. */
static inline unsigned char lwc_misc_interface(unsigned char led_enabled)
{
    return led_enabled ? 2 : 0;
}
#define LWC_LED_INTERFACE 0
#define LWC_PANEL_INTERFACE 1

/* Descriptor template order is misc, panel, LED. Swap the two outer
 * blocks when LED-Wiz is enabled. Each block has equal size. */
static inline unsigned char lwc_descriptor_block(unsigned char block,
                                                 unsigned char led_enabled)
{
    return led_enabled && block != 1 ? 2 - block : block;
}

/* Exact unnumbered report formats for class SET_REPORT / GET_REPORT. */
static inline unsigned char lwc_config_report(unsigned char led_enabled,
    unsigned int iface, unsigned int value, unsigned int length)
{
    return iface == lwc_misc_interface(led_enabled) && value == 0x0300 && length == 12;
}
static inline unsigned char lwc_led_output_report(unsigned char led_enabled,
    unsigned int iface, unsigned int value, unsigned int length)
{
    return led_enabled && iface == LWC_LED_INTERFACE && value == 0x0200 && length == 8;
}
#endif
