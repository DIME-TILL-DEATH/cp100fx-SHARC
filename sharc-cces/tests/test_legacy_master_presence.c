#include "../source/legacy_modules/legacy_master_presence.h"
#include <assert.h>
#include <stdio.h>
#include <math.h>
int main(void)
{
    legacy_master_controls m;legacy_master_state s={0};
    legacy_presence_controls p;legacy_presence_state ps={0};
    assert(legacy_master_init(&m,1000));
    assert(legacy_master_set(&m,10,0x04)&&m.pending&&m.mid_hz==1000);
    assert(legacy_master_set(&m,10,0xd2)&&!m.pending&&m.mid_hz==1234);
    assert(legacy_master_set(&m,10,0)&&!legacy_master_set(&m,10,0)&&m.mid_hz==1234);
    assert(legacy_master_set(&m,8,24)&&legacy_master_set(&m,9,24)&&legacy_master_set(&m,11,24));
    assert(legacy_presence_set(&p,127)&&fabsf(p.gain_db-31)<.00001f);
    assert(legacy_presence_set(&p,0));
    for(unsigned i=0;i<256;i++){
        float x=i?0:1;
        m.enabled=1;
        assert(fabsf(legacy_master_process(&s,&m,x)-x)<.0001f);
        assert(fabsf(legacy_presence_process(&ps,&p,1,x)-x)<.0001f);
    }
    m.enabled=0;assert(legacy_master_process(&s,&m,.25f)==.25f);
    puts("master/presence reference PASS");return 0;
}
