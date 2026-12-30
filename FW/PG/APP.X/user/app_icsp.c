#include "app_common.h"
#include "app_icsp.h"
#include "hardware.h"
#include "vcp.h"

#ifndef APP_ICSP_USE_DEBUG // Enable debug
#define DEBUG_H
#endif

#include "common/debug.h"

#define TG_CODE_BEGIN_ADDR      0x0000
#define TG_CODE_END_ADDR        0x1FFF
#define TG_CODE_ROW_SIZE

#define TG_CONFIG_BEGIN_ADDR    0x2000
#define TG_CONFIG_END_ADDR      0x2007

#define TG_EEPROM_BEGIN_ADDR    0x2100
#define TG_EEPROM_END_ADDR      0x21FF

#define TPROG1  1000 // us
#define TPROG2  100000 // us
#define TPROG3  100000 // us
#define TVHHR   1 // us
#define THLD0   5 // us
#define TSET0   1 // us
#define TSET1   1 // us
#define THLD1   1 // us
#define TDLY1   1 // us
#define TDLY2   1 // us
#define TDLY3   1 // us

typedef enum
{
    WAIT_PORT_OPEN=0,
    ENTER_ICSP_MODE=0,
    GET_NEW_CMD,
    ERASE_CHIP,
    PROGRAM_CHIP,
    REP_OK,
    REP_SKIP,
    REP_ERR,
    PUT_REPORT,
    TASK_EXCEPT
} icsp_task_t;

typedef struct
{
    tick_timer_t Tick;
    uint16_t Cnt;
    icsp_task_t ToDo;
    icsp_task_t DoNext;
    /* AVR64DU28/32 Silicon Errata Issues, 
     USART ? Universal Synchronous and Asynchronous Receiver and Transmitter, 
     Receiver Non-Functional after Detection of Inconsistent Synchronization Field
     */
    uint8_t Rfu;
} __attribute_packed__ taskcxt_t;

typedef struct
{
    uint8_t DgCnt;
    uint16_t Len;
    uint8_t Data[518];
} __attribute_packed__ framecxt_t;

static taskcxt_t TaskCxt;
static framecxt_t FrameCxt;
static uint8_t tmp8;
static uint16_t tmp16;
static uint32_t tmp32;

static void MCLR_PinLow(void) // <editor-fold defaultstate="collapsed" desc="MCLR set low state">
{
    TCA0_Stop();
    TG_MCLR_SetHigh();
} // </editor-fold>

static void MCLR_PinHigh(void) // <editor-fold defaultstate="collapsed" desc="MCLR set high state">
{
    TCA0_Stop();
    TG_MCLR_SetLow();
} // </editor-fold>

static void Wait_TmrOvf(void) // <editor-fold defaultstate="collapsed" desc="Waiting for timer over flow">
{
    TCA0_Stop();
} // </editor-fold>

static void TCA0_SetOVF_Callback(void (*pfnc)(void), uint16_t ms) // <editor-fold defaultstate="collapsed" desc="TCA0_SetOVF_Callback">
{
    TCA0_OverflowCallbackRegister((TCA0_cb_t) pfnc);
    TCA0_PeriodSet(TCA0_TICK_PER_MS*ms);
    TCA0_CounterSet(0);
    TCA0_Start();
} // </editor-fold>

static void icsp_sendbit(bool pgd) // <editor-fold defaultstate="collapsed" desc="Send 1 bit">
{
    TG_PGC_SetHigh();
    _delay_us(TDLY2);

    if(pgd==1)
        TG_PGD_SetHigh();
    else
        TG_PGC_SetLow();
    _delay_us(TDLY1);

    TG_PGC_SetLow();
    _delay_us(TDLY2);
} // </editor-fold>

static bool icsp_getbit(void) // <editor-fold defaultstate="collapsed" desc="Get 1 bit">
{
    TG_PGC_SetHigh();
    _delay_us(TDLY2);
    TG_PGC_SetLow();
    _delay_us(TDLY2);

    if(TG_PGD_GetValue()>0)
        return 1;

    return 0;
} // </editor-fold>

static void icsp_sendcmd(uint8_t cmd) // <editor-fold defaultstate="collapsed" desc="Send 6-bit CMD">
{
    cmd<<=2; // remove 2 MSB
    TG_PGD_SetLow();
    TG_PGD_SetDigitalOutput();

    for(uint8_t i=0; i<8; i++)
    {
        if(cmd&0x80)
            icsp_sendbit(1);
        else
            icsp_sendbit(0);

        cmd<<=1;
    }

    TG_PGD_SetDigitalInput();
} // </editor-fold>

static void icsp_senddata(uint16_t data) // <editor-fold defaultstate="collapsed" desc="Send 16-bit data">
{
    data<<=1; // add stop bit
    data&=0x7FFF; // add start bit
    TG_PGD_SetLow();
    TG_PGD_SetDigitalOutput();

    for(uint8_t i=0; i<16; i++)
    {
        if(data&0x8000)
            icsp_sendbit(1);
        else
            icsp_sendbit(0);

        data<<=1;
    }

    TG_PGD_SetDigitalInput();
} // </editor-fold>

static uint16_t icsp_getdata(void) // <editor-fold defaultstate="collapsed" desc="Get 16-bit data">
{
    uint16_t data=0;
    uint16_t bitmask=1;

    TG_PGD_SetDigitalInput();

    for(uint8_t i=0; i<16; i++)
    {
        if(icsp_getbit())
            data|=bitmask;

        bitmask<<=1;
    }

    data&=0x7FFF; // Clear MSB & LSB
    data>>=1; // Remove LSB

    return data;
} // </editor-fold>

static void Load_Data_User_Program_Memory(uint16_t data) // <editor-fold defaultstate="collapsed" desc="LOAD DATA FOR USER PROGRAM MEMORY COMMAND (PROGRAM/VERIFY)">
{
    icsp_sendcmd(0b010000);
    _delay_us(TDLY2);
    icsp_senddata(data);
} // </editor-fold>

static void Load_Data_User_Data_Memory(uint16_t data) // <editor-fold defaultstate="collapsed" desc="LOAD DATA FOR USER DATA MEMORY COMMAND (PROGRAM/VERIFY)">
{
    icsp_sendcmd(0b110000);
    _delay_us(TDLY2);
    icsp_senddata(data);
} // </editor-fold>

static uint16_t Read_Data_User_Program_Memory(void) // <editor-fold defaultstate="collapsed" desc="READ DATA FROM PROGRAM MEMORY COMMAND (PROGRAM/VERIFY)">
{
    icsp_sendcmd(0b001000);
    _delay_us(TDLY2);

    return icsp_getdata();
} // </editor-fold>

static uint16_t Read_Data_User_Data_Memory(void) // <editor-fold defaultstate="collapsed" desc="READ DATA FROM DATA MEMORY COMMAND (PROGRAM/VERIFY)">
{
    icsp_sendcmd(0b101000);
    _delay_us(TDLY2);

    return icsp_getdata();
} // </editor-fold>

static void Increase_Address(void) // <editor-fold defaultstate="collapsed" desc="INCREMENT ADDRESS COMMAND (PROGRAM/VERIFY)">
{
    icsp_sendcmd(0b011000);
    _delay_us(TDLY2);
} // </editor-fold>

static bool Begin_Erase_Program(void) // <editor-fold defaultstate="collapsed" desc="BEGIN ERASE/PROGRAMING COMMAND (PROGRAM/VERIFY)">
{
    static bool done=1;

    if(TCA0.SINGLE.CTRLA&TCA_SINGLE_ENABLE_bm) // TCA0 is on
        return 0;

    if(done==1)
    {
        done=0;
        icsp_sendcmd(0b000100);
        //_delay_us(TPROG2);
        TCA0_SetOVF_Callback(Wait_TmrOvf, TPROG2/1000);
        return 0;
    }

    done=1;
    return 1;
} // </editor-fold>

static void Chip_Erase(void) // <editor-fold defaultstate="collapsed" desc="CHIP ERASE COMMAND (PROGRAM/VERIFY)">
{
    static bool done=1;

    if(TCA0.SINGLE.CTRLA&TCA_SINGLE_ENABLE_bm) // TCA0 is on
        return 0;

    if(done==1)
    {
        done=0;
        icsp_sendcmd(0b111110);
        //_delay_us(TPROG3);
        TCA0_SetOVF_Callback(Wait_TmrOvf, TPROG3/1000);
        return 0;
    }

    done=1;
    return 1;
} // </editor-fold>

static void End_Program(void) // <editor-fold defaultstate="collapsed" desc="END PROGRAMMING">
{
    icsp_sendcmd(0b101110);
    _delay_us(TDLY2);
} // </editor-fold>

static void Load_Configuration(uint16_t data) // <editor-fold defaultstate="collapsed" desc="LOAD CONFIGURATION">
{
    icsp_sendcmd(0b000000);
    _delay_us(TDLY2);
    icsp_senddata(data);
} // </editor-fold>

static bool EnterICSP(void) // <editor-fold defaultstate="collapsed" desc="Enter ICSP mode">
{
    static uint8_t next=0;
    uint16_t IDLocation[4];
    uint16_t deviceID;
    uint8_t i;

    switch(next)
    {
        case 0: // enable target MCU power, enter HVP
        {
            VTG_EN_N_SetLow();

            if(MCLR_PinSet(PIN_HVP))
            {
                next++;
                _delay_us(THLD0);
            }

            break;
        }

        case 1: // get chip ID
        {
            Load_Configuration(); // Set PC=2000h

            for(i=0; i<4; i++)
            {
                IDLocation[i]=Read_Data_User_Program_Memory();
                Increase_Address(); // PC++
            }

            Increase_Address(); // PC=2004h
            Increase_Address(); // PC=2005h
            deviceID=Read_Data_User_Program_Memory();
            deviceID>>=4;

            if(deviceID==0b0011100010)
            {
                next=0;
                return 1;
            }

            next++;
            break;
        }

        case 2: // Exit HVP
        default:
        {
            if(MCLR_PinSet(PIN_LOW))
            {
                next=0;
                _delay_us(THLD0);
            }

            break;
        }
    }

    return 0;
} // </editor-fold>

bool MCLR_PinSet(uint8_t mode) // <editor-fold defaultstate="collapsed" desc="MCLR Pin function">
{
    static uint8_t lastMode=0xFF;

    if(TCA0.SINGLE.CTRLA&TCA_SINGLE_ENABLE_bm) // TCA0 is on
        return 0;

    if(lastMode==PIN_PULSE_LOW)
        lastMode=PIN_HIGH;

    if(lastMode!=mode)
    {
        lastMode=mode;

        switch(mode)
        {
            case PIN_HVP:
            {
                TG_MCLR_SetHigh(); // pull low first
                VPP_EN_SetHigh();
                // Delay 100ms then set low
                TCA0_SetOVF_Callback(MCLR_PinLow, 100);
                break;
            }

            case PIN_HIGH:
            {
                if(VPP_EN_GetValue()>0)
                {
                    VPP_EN_SetLow();
                    TG_MCLR_SetHigh();
                    TCA0_SetOVF_Callback(MCLR_PinLow, 100);
                }
                else
                    TG_MCLR_SetLow();
                break;
            }

            case PIN_LOW:
            {
                if(VPP_EN_GetValue()>0)
                    VPP_EN_SetLow();

                TG_MCLR_SetHigh();
                break;
            }

            case PIN_PULSE_LOW:
            default:
            {
                if(VPP_EN_GetValue()>0)
                    VPP_EN_SetLow();

                TG_MCLR_SetHigh();
                TCA0_SetOVF_Callback(MCLR_PinHigh, 500);
                break;
            }
        }

        return 0;
    }

    return 1;
} // </editor-fold>

appstate_t APP_ICSP_Tasks(void) // <editor-fold defaultstate="collapsed" desc="APP ICSP task">
{
    if(VCP_IsOpenned())
    {
        if(USB_CDCGetBaud>115200)
        {
            if(TaskCxt.DoNext==WAIT_PORT_OPEN)
            {
                TaskCxt.DoNext=ENTER_ICSP_MODE;
            }
        }
        else if(TaskCxt.DoNext!=WAIT_PORT_OPEN)
        {
            TaskCxt.DoNext=TASK_EXCEPT;
        }
    }
    else if(TaskCxt.DoNext!=WAIT_PORT_OPEN)
    {
        TaskCxt.DoNext=TASK_EXCEPT;
    }

    switch(TaskCxt.DoNext)
    {
        case WAIT_PORT_OPEN:
        {
            break;
        }

        case ENTER_ICSP_MODE:
        {
            if(EnterICSP())
            {
                TaskCxt.DoNext=GET_NEW_CMD;
                TaskCxt.Cnt=0;
                FrameCxt.DgCnt=0;
                FrameCxt.Len=0xFFFF;
                Tick_Timer_Reset(TaskCxt.Tick);
            }
            else
                TaskCxt.DoNext=TASK_EXCEPT;

            break;
        }

        case GET_NEW_CMD:
        {
            if(VCP_IsRxReady())
            {
                tmp8=VCP_RxByte();
                LED_BUSY_SetHigh();

                if(FrameCxt.Len==0xFFFF) // Find start byte
                {
                    if(tmp8=='\n') // start byte
                    {
                        FrameCxt.Len=0;
                        FrameCxt.DgCnt=0;
                        FrameCxt.Data[0]=0;
                    }
                }
                else if(tmp8=='\r') // Stop byte
                {
                    if(FrameCxt.Len!=518)
                    {
                        TaskCxt.DoNext=REP_ERR;
                        TaskCxt.ToDo=GET_NEW_CMD;
                        break;
                    }

                    tmp16=make16(&FrameCxt.Data[516]);

                    if(tmp16==crc16_ccitt_calc(&FrameCxt.Data[0], 516))
                    {
                        tmp32=make32(&FrameCxt.Data[0]);
                    }
                    else
                    {
                        TaskCxt.DoNext=REP_ERR;
                        TaskCxt.ToDo=GET_NEW_CMD;
                    }
                }
                else if(is_hex_data(tmp8))
                {
                    if(FrameCxt.Len>=518)
                    {
                        FrameCxt.Len=0;
                    }

                    FrameCxt.Data[FrameCxt.Len]<<=4;
                    FrameCxt.Data[FrameCxt.Len]|=AHex2Bcd(tmp8);

                    if(++FrameCxt.DgCnt>=2)
                    {
                        FrameCxt.Len++;
                        FrameCxt.DgCnt=0;
                        FrameCxt.Data[FrameCxt.Len]=0;
                    }
                }
                else
                {
                    FrameCxt.Len=0xFFFF;
                }

                Tick_Timer_Reset(TaskCxt.Tick);
            }
            break;
        }

        case ERASE_CHIP:
        {
            break;
        }

        case PROGRAM_CHIP:
        {
            break;
        }

        case REP_OK: // Success
        {
            FrameCxt.Data[0]='\n';
            FrameCxt.Data[1]='O';
            FrameCxt.Data[2]='K';
            FrameCxt.Data[3]='\r';
            FrameCxt.Data[4]='\0';
            FrameCxt.Len=0;
            TaskCxt.DoNext=PUT_REPORT;
            break;
        }

        case REP_SKIP: // Skip
        {
            FrameCxt.Data[0]='\n';
            FrameCxt.Data[1]='S';
            FrameCxt.Data[2]='K';
            FrameCxt.Data[3]='\r';
            FrameCxt.Data[4]='\0';
            FrameCxt.Len=0;
            TaskCxt.DoNext=PUT_REPORT;
            break;
        }

        case REP_ERR: // Error
        {
            FrameCxt.Data[0]='\n';
            FrameCxt.Data[1]='E';
            FrameCxt.Data[2]='R';
            FrameCxt.Data[3]='\r';
            FrameCxt.Data[4]='\0';
            FrameCxt.Len=0;
            TaskCxt.DoNext=PUT_REPORT;
            break;
        }

        case PUT_REPORT:
        {
            if(VCP_IsTxReady())
            {
                VCP_TxByte(FrameCxt.Data[FrameCxt.Len++]);

                if(FrameCxt.Data[FrameCxt.Len]=='\0')
                {
                    TaskCxt.DoNext=TaskCxt.ToDo;
                    FrameCxt.Len=0xFFFF;
                    LED_BUSY_SetLow();
                }
            }

            break;
        }

        case TASK_EXCEPT:
        default:
        {
            MCLR_PinSet(PIN_PULSE_LOW);
            TaskCxt.DoNext=WAIT_PORT_OPEN;
            TaskCxt.Cnt=0;
            Tick_Timer_Reset(TaskCxt.Tick);
            break;
        }
    }

    if(TG_MCLR_GetValue()==0) // <editor-fold defaultstate="collapsed" desc="LED TGRDY task">
    {
        static tick_t Tdelay=990;
        static tick_timer_t TickLed=TICK_INIT_VAL;

        if(Tick_Timer_Is_Over_Ms(TickLed, Tdelay))
        {
            if(LED_TGRDY_GetValue()>0)
            {
                LED_TGRDY_SetLow();
                Tdelay=2990;
            }
            else
            {
                LED_TGRDY_SetHigh();
                Tdelay=10;
            }
        }

        return APP_STATE_DONE;
    }

    LED_TGRDY_SetHigh(); // </editor-fold>

    return APP_STATE_BUSY;
} // </editor-fold>

void APP_ICSP_Init(void) // <editor-fold defaultstate="collapsed" desc="APP ICSP init">
{
    Tick_Timer_Init(NULL);
    LED_TGRDY_SetLow();
    LED_BUSY_SetLow();
    MCLR_PinSet(PIN_HIGH);
    TaskCxt.DoNext=WAIT_PORT_OPEN;
    TaskCxt.Cnt=0;
    Tick_Timer_Reset(TaskCxt.Tick);
} // </editor-fold>
