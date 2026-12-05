#include "hardware.h"
#include "app.h"
#include "vcp.h"
#include "internal_memory_maps.h"
#include "system/system_tick.h"

#ifndef APP_USE_DEBUG // Enable debug
#define DEBUG_H
#endif

#include "common/debug.h"

static struct
{
    tick_timer_t Tick;
    uint16_t Cnt;
    uint8_t DoNext;
} TaskCxt;

void APP_Tasks(void) // <editor-fold defaultstate="collapsed" desc="APP task">
{
    if(Tick_Timer_Is_Over_Ms(TaskCxt.Tick, 500))
        LED_BUSY_Toggle();
    
    if(VCP_IsOpenned())
    {
        if(VCP_IsTxReady())
        {
            if(VCP_IsRxReady())
            {
                VCP_TxByte(VCP_RxByte());
            }
        }
    }
} // </editor-fold>

void APP_Init(void) // <editor-fold defaultstate="collapsed" desc="APP init">
{
    Tick_Timer_Init(NULL);
    LED_TGRDY_SetLow();
    LED_BUSY_SetLow();
    Tick_Timer_Reset(TaskCxt.Tick);
} // </editor-fold>
