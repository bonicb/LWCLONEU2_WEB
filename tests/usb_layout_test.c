#include "usb_layout.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    for (unsigned mask=0; mask<64; ++mask) {
        unsigned led=!!(mask&32);
        assert(lwc_misc_interface(led)==(led?2:0));
        assert(lwc_descriptor_block(0,led)==(led?2:0));
        assert(lwc_descriptor_block(1,led)==1);
        if(led) assert(lwc_descriptor_block(2,led)==0);
        for(unsigned iface=0;iface<4;++iface) {
            assert(lwc_led_output_report(led,iface,0x0200,8)==(led&&iface==0));
            assert(lwc_config_report(led,iface,0x0300,12)==(iface==(led?2u:0u)));
            assert(!lwc_led_output_report(led,iface,0x0201,8));
            assert(!lwc_led_output_report(led,iface,0x0200,12));
            assert(!lwc_led_output_report(led,iface,0x0300,8));
            assert(!lwc_config_report(led,iface,0x0301,12));
            assert(!lwc_config_report(led,iface,0x0300,8));
            assert(!lwc_config_report(led,iface,0x0200,12));
        }
    }
    assert(!lwc_led_output_report(1,256,0x0200,8));
    assert(!lwc_config_report(0,256,0x0300,12));
    puts("USB layout and report routing passed (all 64 masks)");
}
