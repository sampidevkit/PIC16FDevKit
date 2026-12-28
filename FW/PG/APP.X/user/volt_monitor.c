#include "hardware.h"
#include "volt_monitor.h"
#include "misc/util.h"
#include "system/system_tick.h"

#define ADC_VREF 2048 // mV
#define ADC_RES 1024 // 10-bit

enum
{
    VOLT_MONI_IDLE=0,
    VOLT_MONI_CHANNEL_SEL,
    VOLT_MONI_SAMPLING,
    VOLT_MONI_CONVERT
};

static uint8_t donext;
static uint8_t channel;
static tick_timer_t tick;
static uint32_t adcbuf[NUM_OF_VOLT_CHANNEL];
static uint32_t iirbuf[NUM_OF_VOLT_CHANNEL];

uint16_t VOLT_MONI_GetVolt(uint8_t ch)
{
    uint32_t tmp=0;

    if(ch<NUM_OF_VOLT_CHANNEL)
    {
        tmp=adcbuf[ch];
        tmp*=ADC_VREF;
    }

    switch(ch)
    {
        case CHANNEL_VBUS_DET:
        case CHANNEL_VDDTG_SEN:
        {
            tmp*=51;
            tmp/=(51+470);
            break;
        }

        case CHANNEL_VPP_SEN:
        {
            tmp*=10;
            tmp/=(10+191);
            break;
        }

        case CHANNEL_VDD_MCU:
        {
            tmp*=10;
            break;
        }

        default:
        {
            break;
        }
    }

    tmp/=ADC_RES;

    return (uint16_t) tmp;
}

void VOLT_MONI_Init(void)
{
    for(channel=0; channel<NUM_OF_VOLT_CHANNEL; channel++)
    {
        iirbuf[channel]=0;
        adcbuf[channel]=0;
    }

    donext=VOLT_MONI_IDLE;
    channel=CHANNEL_VBUS_DET;
    Tick_Timer_Reset(tick);
}

void VOLT_MONI_Tasks(void)
{
    switch(donext)
    {
        case VOLT_MONI_IDLE:
        {
            if(Tick_Timer_Is_Over_Ms(tick, 100))
            {
                donext++;
                channel=CHANNEL_VBUS_DET;
                ADC0_Enable();
            }
            
            break;
        }

        case VOLT_MONI_CHANNEL_SEL:
        {
            donext++;
            ADC0_ConversionStop();

            switch(channel)
            {
                case CHANNEL_VBUS_DET:
                {
                    ADC0_ChannelSelect(VBUS_DET);
                    break;
                }

                case CHANNEL_VPP_SEN:
                {
                    ADC0_ChannelSelect(VPP_SEN);
                    break;
                }
                case CHANNEL_VDDTG_SEN:
                {
                    ADC0_ChannelSelect(VDDTG_SEN);
                    break;
                }
                case CHANNEL_VDD_MCU:
                {
                    ADC0_ChannelSelect(ADC0_CHANNEL_VDDDIV10);
                    break;
                }

                default:
                {
                    ADC0_ChannelSelect(ADC0_CHANNEL_GND);
                    break;
                }
            }

            ADC0_ConversionStart();
            break;
        }

        case VOLT_MONI_SAMPLING:
        {
            if(ADC0_IsConversionDone())
            {
                donext++;
            }

            break;
        }

        case VOLT_MONI_CONVERT:
        {
            adcbuf[channel]=iir(&iirbuf[channel], (uint16_t) ADC0_ConversionResultGet(), 2);

            if(++channel>=NUM_OF_VOLT_CHANNEL)
            {
                ADC0_Disable();
                donext=VOLT_MONI_IDLE;
            }
            else
            {
                donext=VOLT_MONI_CHANNEL_SEL;
            }
            break;
        }

        default:
        {
            break;
        }
    }
}
