#include "app_common.h"
#include "app_icsp.h"
#include "hardware.h"
#include "vcp.h"

#ifndef APP_ICSP_USE_DEBUG // Enable debug
#define DEBUG_H
#endif

#include "common/debug.h"

static struct
{
    tick_timer_t Tick;
    uint16_t Cnt;
    uint8_t DoNext;
} __attribute_packed__ TaskCxt;

void MCLR_PinSet(uint8_t mode)
{
    if(mode==PIN_HVP)
    {
        TG_MCLR_SetHigh(); // pull low first
        VPP_EN_SetHigh();
        TG_MCLR_SetLow();
    }
    else if(mode==PIN_HIGH)
    {
        if(VPP_EN_GetValue()>0)
        {
            VPP_EN_SetLow();
            TG_MCLR_SetHigh(); // pull low first
        }

        TG_MCLR_SetLow();
    }
    else
    {
        if(VPP_EN_GetValue()>0)
            VPP_EN_SetLow();

        TG_MCLR_SetLow();
    }
}

appstate_t APP_ICSP_Tasks(void) // <editor-fold defaultstate="collapsed" desc="APP ICSP task">
{
    return APP_STATE_BUSY;
} // </editor-fold>

void APP_ICSP_Init(void) // <editor-fold defaultstate="collapsed" desc="APP ICSP init">
{
    Tick_Timer_Init(NULL);
    LED_TGRDY_SetLow();
    LED_BUSY_SetLow();
    Tick_Timer_Reset(TaskCxt.Tick);
} // </editor-fold>
