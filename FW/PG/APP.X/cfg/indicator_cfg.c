#include "misc/indicator.h"
#include "hardware.h"

static ind_cxt_t IndCfg1={
    .IO.ACTIVELOGIC=HIGH,
    .IO.Pin=PIN_A4,
    .Next=NULL
};

static ind_cxt_t IndCfg0={
    .IO.ACTIVELOGIC=HIGH,
    .IO.Pin=PIN_A5,
    .Next=&IndCfg1
};

ind_cxt_t *Indicator_Hal_Init(void)
{
    return &IndCfg0;
}
