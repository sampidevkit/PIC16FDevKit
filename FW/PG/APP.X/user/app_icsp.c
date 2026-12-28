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
