#include "hardware.h"
#include "bld.h"
#include "vcp.h"
#include "internal_memory_maps.h"
#include "system/system_tick.h"

#ifndef BLD_USE_DEBUG // Enable debug
#define DEBUG_H
#endif

#include "common/debug.h"

#define CRC16_CCITT_POLY  0x1021U
#define CRC16_CCITT_INIT  0xFFFFU

typedef enum
{
    WAIT_PORT_OPEN=0,
    GET_NEW_CMD,
    REP_OK,
    REP_SKIP,
    REP_ERR,
    PUT_REPORT,
    TASK_EXCEPT
} bld_task_t;

typedef struct
{
    tick_timer_t Tick;
    uint16_t Cnt;
    bld_task_t ToDo;
    bld_task_t DoNext;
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

typedef void (*func_ptr_t)(void);

static taskcxt_t TaskCxt;
static framecxt_t FrameCxt;
static uint8_t tmp8;
static uint16_t tmp16;
static uint32_t tmp32;

static bool BLD_TRIG_GetValue(void) // <editor-fold defaultstate="collapsed" desc="Check BLD trigger">
{
    if(BT_FNC_N_GetValue()==0)
        return 1;

    if(NoInitMem()->Boot==BOOT_KEY)
        return 1;

    return 0;
} // </editor-fold>

static uint16_t crc16_ccitt_update(uint16_t crc, const uint8_t *data, uint16_t len) // <editor-fold defaultstate="collapsed" desc="CRC16-CCITT">
{
    if((data==NULL)||(len==0U))
    {
        return crc;
    }

    const uint8_t *p=data;

    while(len-- >0U)
    {
        crc^=(uint16_t) (*p++)<<8;

        for(uint8_t bit=0U; bit<8U; bit++)
        {
            if((crc&0x8000U)!=0U)
            {
                crc=(uint16_t) ((crc<<1) ^ CRC16_CCITT_POLY);
            }
            else
            {
                crc=(uint16_t) (crc<<1);
            }
        }
    }

    return crc;
} // </editor-fold>

static uint16_t crc16_ccitt_calc(const uint8_t *data, uint16_t len) // <editor-fold defaultstate="collapsed" desc="CRC16-CCITT Calculation">
{
    return crc16_ccitt_update(CRC16_CCITT_INIT, data, len);
} // </editor-fold>

static void Jump2App(void) // <editor-fold defaultstate="collapsed" desc="Jump to application">
{
    tmp16=pgm_read_byte_near(AppCodeMem()->BEGIN_ADDR+1);
    tmp16<<=8;
    tmp16|=pgm_read_byte_near(AppCodeMem()->BEGIN_ADDR);

    if(0xFFFF!=tmp16)
    {
        func_ptr_t jump_func;

        ccp_write_io((void *) &(CPUINT.CTRLA), (CPUINT.CTRLA|CPUINT_IVSEL_bm));
        ccp_write_io((void *) &NVMCTRL.CTRLB, 0x01); // Enable Boot Section Lock
        tmp16=(uint16_t) (AppCodeMem()->BEGIN_ADDR>>1);
        jump_func=(func_ptr_t) tmp16;
        jump_func();
    }
} // </editor-fold>

void BLD_Tasks(void) // <editor-fold defaultstate="collapsed" desc="BLD task">
{
    if(VCP_IsOpenned())
    {
        if(TaskCxt.DoNext==WAIT_PORT_OPEN)
        {
            TaskCxt.DoNext=GET_NEW_CMD;
            TaskCxt.Cnt=0;
            FrameCxt.DgCnt=0;
            FrameCxt.Len=0xFFFF;
            LED_BUSY_SetLow();
            Tick_Timer_Reset(TaskCxt.Tick);
        }
    }
    else if(TaskCxt.DoNext!=WAIT_PORT_OPEN)
    {
        TaskCxt.DoNext=WAIT_PORT_OPEN;
        TaskCxt.Cnt=0;
        Tick_Timer_Reset(TaskCxt.Tick);
        LED_TGRDY_SetHigh();
    }
    else if(Tick_Timer_Is_Over_Ms(TaskCxt.Tick, 100))
    {
        LED_BUSY_Toggle();

        if(TaskCxt.Cnt<300)
        {
            TaskCxt.Cnt++;
        }
        else
        {
            TaskCxt.DoNext=TASK_EXCEPT;
        }
    }

    switch(TaskCxt.DoNext)
    {
        case WAIT_PORT_OPEN:
        {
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

                        if((tmp32>=AppCodeMem()->BEGIN_ADDR)&&(tmp32<AppCodeMem()->END_ADDR))
                        {
                            FLASH_PageErase(FLASH_ErasePageAddressGet(tmp32));
                            while(FLASH_IsBusy());
                            FLASH_RowWrite(tmp32, &FrameCxt.Data[4]);
                            while(FLASH_IsBusy());
                            TaskCxt.DoNext=REP_OK;
                            TaskCxt.ToDo=GET_NEW_CMD;
                        }
                        else if(tmp32==0xFFFFFFFF)
                        {
                            TaskCxt.DoNext=REP_OK;
                            TaskCxt.ToDo=TASK_EXCEPT;
                        }
                        else
                        {
                            TaskCxt.DoNext=REP_SKIP;
                            TaskCxt.ToDo=GET_NEW_CMD;
                        }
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
            LED_BUSY_SetLow();
            NoInitMem()->Boot=0x0000;
            Jump2App();
            NoInitMem()->Boot=BOOT_KEY;
            SoftReset();
            while(1);
        }
    }
} // </editor-fold>

void BLD_Init(void) // <editor-fold defaultstate="collapsed" desc="BLD init">
{
    Tick_Timer_Init(NULL);

    if(BLD_TRIG_GetValue())
    {
        //TaskCxt.ToDo=GET_NEW_CMD;
        TaskCxt.DoNext=WAIT_PORT_OPEN;
        TaskCxt.Cnt=0;
        Tick_Timer_Reset(TaskCxt.Tick);
        LED_TGRDY_SetHigh();
    }
    else
    {
        LED_TGRDY_SetLow();
        Jump2App();
        NoInitMem()->Boot=BOOT_KEY;
        SoftReset();
        while(1);
    }
} // </editor-fold>
