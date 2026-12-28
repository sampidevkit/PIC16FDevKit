#include "hardware.h"
#include "vcp.h"
#include "app_icsp.h"
#include "app_uart.h"
#include "volt_monitor.h"
#include "internal_memory_maps.h"
#include "common/debug.h"
#include "system/soft_rtcc.h"
#include "app_common.h"
#include "misc/util.h"
#include "misc/button.h"

ISR(BADISR_vect) // <editor-fold defaultstate="collapsed" desc="System Exception">
{
    NoInitMem()->Except=MAGIC_EXCEPT_KEY;
    MagicKey_Update();
} // </editor-fold>

public time_t GetBuildTimeStamp(void) // <editor-fold defaultstate="collapsed" desc="Get build time stamp">
{
    static const char __BUILD_DATE_TIME__[]={__DATE__ "-" __TIME__};
    struct tm tmBuild;
    time_t tsBuild;
    uint8_t i=0;

    //__BUILD_DATE_TIME__[] = "May 28 2026-15:44:38";
    if(strstr(__BUILD_DATE_TIME__, "Jan")!=NULL)
        tmBuild.tm_mon=1;
    else if(strstr(__BUILD_DATE_TIME__, "Feb")!=NULL)
        tmBuild.tm_mon=2;
    else if(strstr(__BUILD_DATE_TIME__, "Mar")!=NULL)
        tmBuild.tm_mon=3;
    else if(strstr(__BUILD_DATE_TIME__, "Apr")!=NULL)
        tmBuild.tm_mon=4;
    else if(strstr(__BUILD_DATE_TIME__, "May")!=NULL)
        tmBuild.tm_mon=5;
    else if(strstr(__BUILD_DATE_TIME__, "Jun")!=NULL)
        tmBuild.tm_mon=6;
    else if(strstr(__BUILD_DATE_TIME__, "Jul")!=NULL)
        tmBuild.tm_mon=7;
    else if(strstr(__BUILD_DATE_TIME__, "Aug")!=NULL)
        tmBuild.tm_mon=8;
    else if(strstr(__BUILD_DATE_TIME__, "Sep")!=NULL)
        tmBuild.tm_mon=9;
    else if(strstr(__BUILD_DATE_TIME__, "Oct")!=NULL)
        tmBuild.tm_mon=10;
    else if(strstr(__BUILD_DATE_TIME__, "Nov")!=NULL)
        tmBuild.tm_mon=11;
    else
        tmBuild.tm_mon=12;

    while(is_number(__BUILD_DATE_TIME__[++i])==(-1));
    tmBuild.tm_mday=UIntParse(&__BUILD_DATE_TIME__[i++]);
    while(is_number(__BUILD_DATE_TIME__[i++])!=(-1));
    tmBuild.tm_year=UIntParse(&__BUILD_DATE_TIME__[i++]);
    while(is_number(__BUILD_DATE_TIME__[i++])!=(-1));
    tmBuild.tm_hour=UIntParse(&__BUILD_DATE_TIME__[i++]);
    while(is_number(__BUILD_DATE_TIME__[i++])!=(-1));
    tmBuild.tm_min=UIntParse(&__BUILD_DATE_TIME__[i++]);
    while(is_number(__BUILD_DATE_TIME__[i++])!=(-1));
    tmBuild.tm_sec=UIntParse(&__BUILD_DATE_TIME__[i++]);
    tsBuild=RTCC_mktimestamp(&tmBuild)-25200U; // convert to UTC

    return tsBuild;
} // </editor-fold>

public void System_Display(void) // <editor-fold defaultstate="collapsed" desc="System info display">
{
    __dbs("\nPIC16F877A EVALUATION KIT");
    __dbs("\nHardware: xxxxxxxxxxxxxxx");
    __dbs("\nFirmware: ");
    display_time(GetBuildTimeStamp());
    __dbsu("\r\nClock: ", F_CPU);
    __dbs(" Hz\r\nReset: ");
    __dbh2(RSTCTRL_RSTFR);
    __dbs(" ");

    if(bit_test(RSTCTRL_RSTFR, 5))
        __dbs("UPDI ");

    if(bit_test(RSTCTRL_RSTFR, 4))
        __dbs("SW ");

    if(bit_test(RSTCTRL_RSTFR, 3))
        __dbs("WDT ");

    if(bit_test(RSTCTRL_RSTFR, 2))
        __dbs("MCLR ");

    if(bit_test(RSTCTRL_RSTFR, 1))
        __dbs("BOR ");

    if(bit_test(RSTCTRL_RSTFR, 0))
        __dbs("POD");
} // </editor-fold>

int main(void) // <editor-fold defaultstate="collapsed" desc="Main">
{
    static bt_cxt_t BtCxt;
    static tick_t Tdelay=990;
    static tick_timer_t TickLed=TICK_INIT_VAL;

    SYSTEM_Initialize();
    RTC_SetPITIsrCallback(RTCC_PPS_IsrCb);
    Tick_Timer_Init(NULL);
    BUTTON_Init(&BtCxt, NULL, NULL, NULL);
    VCP_Init();
    VOLT_MONI_Init();
    APP_ICSP_Init();
    APP_UART_Init();

    while(1)
    {
        int8_t stt;

        ClrWdt();
        VCP_Tasks();
        VOLT_MONI_Tasks();

        if(Tick_Timer_Is_Over_Ms(TickLed, Tdelay))
        {
            if(LED_BUSY_GetValue()>0)
            {
                LED_BUSY_SetLow();
                Tdelay=990;
            }
            else
            {
                LED_BUSY_SetHigh();
                Tdelay=10;
            }
        }

        stt=APP_ICSP_Tasks();

        if(stt==APP_STATE_BUSY)
            continue;
        else if(stt==APP_STATE_ERROR)
            break;

        if(APP_UART_Tasks()==APP_STATE_ERROR)
            break;

        switch(BUTTON_GetState(&BtCxt, (BT_FNC_N_GetValue()>0)))
        {
            case SINGLE_PRESS:
            {
                MCLR_PinSet(PIN_PULSE_LOW);
                break;
            }

            case DOUBLE_PRESS:
            {
                break;
            }

            case HOLD_PRESS:
            {
                NoInitMem()->Boot=BOOT_KEY;
                SoftReset();
                break;
            }

            default:
            {
                break;
            }
        }
    }

    RSTCTRL_clear_reset_cause();
    POWER_LowPowerModeEnter(POWER_PDOWN_MODE);

    return 0;
} // </editor-fold>
