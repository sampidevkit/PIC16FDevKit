/**
 * ADC0 Generated Driver File
 *
 * @file adc0.c
 *
 * @ingroup  adc0
 *
 * @brief This file contains the driver code for the ADC0 module.
 *
 * @version ADC0 Driver Version 2.0.1
 *
 * @version ADC0 Package Version 2.0.1
*/

/*
© [2026] Microchip Technology Inc. and its subsidiaries.

    Subject to your compliance with these terms, you may use Microchip 
    software and any derivatives exclusively with Microchip products. 
    You are responsible for complying with 3rd party license terms  
    applicable to your use of 3rd party software (including open source  
    software) that may accompany Microchip software. SOFTWARE IS ?AS IS.? 
    NO WARRANTIES, WHETHER EXPRESS, IMPLIED OR STATUTORY, APPLY TO THIS 
    SOFTWARE, INCLUDING ANY IMPLIED WARRANTIES OF NON-INFRINGEMENT,  
    MERCHANTABILITY, OR FITNESS FOR A PARTICULAR PURPOSE. IN NO EVENT 
    WILL MICROCHIP BE LIABLE FOR ANY INDIRECT, SPECIAL, PUNITIVE, 
    INCIDENTAL OR CONSEQUENTIAL LOSS, DAMAGE, COST OR EXPENSE OF ANY 
    KIND WHATSOEVER RELATED TO THE SOFTWARE, HOWEVER CAUSED, EVEN IF 
    MICROCHIP HAS BEEN ADVISED OF THE POSSIBILITY OR THE DAMAGES ARE 
    FORESEEABLE. TO THE FULLEST EXTENT ALLOWED BY LAW, MICROCHIP?S 
    TOTAL LIABILITY ON ALL CLAIMS RELATED TO THE SOFTWARE WILL NOT 
    EXCEED AMOUNT OF FEES, IF ANY, YOU PAID DIRECTLY TO MICROCHIP FOR 
    THIS SOFTWARE.
*/

// Section: Included Files

#include "../adc0.h"
#include "../adc_types.h"

static void (*ADC0_ThresholdCallback)(void) = NULL;
static void (*ADC0_ConversionDoneCallback)(void) = NULL;
static void (*ADC0_ResultReadyCallback)(void) = NULL;
static void (*ADC0_TriggerOverrunCallback)(void) = NULL;
static void (*ADC0_SampleOverwriteCallback)(void) = NULL;
static void (*ADC0_ResultOverwriteCallback)(void) = NULL;

// Section: ADC Module APIs

void ADC0_Initialize(void)
{
    ADC0.CTRLB = (ADC_PRESC_DIV24_gc);              /* PRESC (CLK_PER divided by 24) */
    ADC0.CTRLC = (ADC_REFSEL_2V048_gc);             /* REFSEL (2.048V) */
    ADC0.CTRLD = (ADC_WINCM_NONE_gc)                /* WINCM (No Window Comparison) */
				|(1U << ADC_WINSRC_bp);             /* WINSRC (enabled) */
    ADC0.CTRLE = 0xFFU;                             /* SAMPDUR (0xFF) */
    ADC0.CTRLF = (1U << ADC_FREERUN_bp)             /* FREERUN (enabled) */
				|(0U << ADC_LEFTADJ_bp)             /* LEFTADJ (disabled) */
				|(ADC_SAMPNUM_NONE_gc);             /* SAMPNUM (No accumulation) */
    ADC0.COMMAND = (ADC_MODE_SINGLE_10BIT_gc)         /* MODE (SINGLE_10BIT) */
				|(ADC_START_STOP_gc);               /* START (Stop/No ongoing conv) */
    ADC0.DBGCTRL = (0U << ADC_DBGRUN_bp);             /* DBGRUN (disabled) */
    ADC0.MUXPOS = (ADC_MUXPOS_AIN6_gc);              /* MUXPOS (AIN6) */
    ADC0.WINLT = 0x0U;                              /* WINLT (0x0) */
    ADC0.WINHT = 0x0U;                              /* WINHT (0x0) */
    ADC0.INTCTRL = (0U << ADC_RESOVR_bp)              /* RESOVR (disabled) */
				|(0U << ADC_RESRDY_bp)              /* RESRDY (disabled) */
				|(0U << ADC_SAMPOVR_bp)             /* SAMPOVR (disabled) */
				|(0U << ADC_SAMPRDY_bp)             /* SAMPRDY (disabled) */
				|(0U << ADC_TRIGOVR_bp)             /* TRIGOVR (disabled) */
				|(0U << ADC_WCMP_bp);               /* WCMP (disabled) */
    ADC0.CTRLA = (1U << ADC_ENABLE_bp)              /* ENABLE (enabled) */
				|(0U << ADC_LOWLAT_bp)              /* LOWLAT (disabled) */
				|(1U << ADC_RUNSTBY_bp);            /* RUNSTBY (enabled) */
}

void ADC0_Deinitialize(void)
{
    ADC0.CTRLA = 0x0U;
    ADC0.CTRLB = 0x0U;
    ADC0.CTRLC = 0x0U;
    ADC0.CTRLD = 0x0U;
    ADC0.CTRLE = 0x0U;
    ADC0.CTRLF = 0x0U;
    ADC0.COMMAND = 0x0U;
    ADC0.DBGCTRL = 0x0U;
    ADC0.MUXPOS = 0x0U;
    ADC0.WINLT = 0x0U;
    ADC0.WINHT = 0x0U;
    ADC0.INTCTRL =0x0U;
    ADC0.INTFLAGS =0x0U;
}

void ADC0_Enable(void)
{
    ADC0.CTRLA |= ADC_ENABLE_bm;
}

void ADC0_Disable(void)
{
    ADC0.CTRLA &= ~ADC_ENABLE_bm;
}

void ADC0_ChannelSelect(adc_channel_t channel)
{
    ADC0.MUXPOS = ((ADC0.MUXPOS & ~ADC_MUXPOS_gm) | (ADC_MUXPOS_gm & (uint8_t)channel));
}

adc_result_t ADC0_ChannelSelectAndConvert(adc_channel_t channel)
{
    ADC0.MUXPOS = ((ADC0.MUXPOS & ~ADC_MUXPOS_gm) | (ADC_MUXPOS_gm & (uint8_t)channel));
    ADC0.COMMAND = (ADC0.COMMAND & ~ADC_START_gm) | (ADC_START_gm & ADC_START_IMMEDIATE_gc);
    while(0U != ((uint16_t)ADC0.STATUS & (uint16_t)ADC_ADCBUSY_bm))
    {
        // Wait for conversion to finish
    }
    return (adc_result_t)(ADC0.SAMPLE);
}

void ADC0_ConversionStart(void)
{
    ADC0.COMMAND = (ADC0.COMMAND & ~ADC_START_gm) | (ADC_START_gm & ADC_START_IMMEDIATE_gc);
}

void ADC0_ConversionStop(void)
{
    ADC0.COMMAND = (ADC0.COMMAND & ~ADC_START_gm);
}

bool ADC0_IsConversionDone(void)
{
    return (bool)(!(ADC0.STATUS & ADC_ADCBUSY_bm));
}

adc_result_t ADC0_ConversionResultGet(void)
{
    return (adc_result_t)(ADC0.SAMPLE);
}

void ADC0_ComputationModeSet(adc_computation_mode_t computationMode)
{
    ADC0.COMMAND = (uint8_t)(((ADC0.COMMAND & ~ADC_MODE_gm) | (((uint8_t)((uint8_t)computationMode << ADC_MODE_gp)) & ADC_MODE_gm)));
}

void ADC0_ThresholdModeSet(adc_threshold_mode_t thresholdMode)
{
    ADC0.CTRLD = (uint8_t)(((ADC0.CTRLD & ~ADC_WINCM_gm) | ((uint8_t)thresholdMode & ADC_WINCM_gm)));
}

void ADC0_UpperThresholdSet(adc_threshold_t upperThreshold)
{
    ADC0.WINHT = (uint16_t)upperThreshold;
}

void ADC0_LowerThresholdSet(adc_threshold_t lowerThreshold)
{
    ADC0.WINLT = (uint16_t)lowerThreshold;
}

void ADC0_SampleRepeatCountSet(adc_repeat_count_t repeatCount)
{
    ADC0.CTRLF = (uint8_t)(((ADC0.CTRLF & ~ADC_SAMPNUM_gm) | (ADC_SAMPNUM_gm & (uint8_t)repeatCount)));
}

adc_accumulate_t ADC0_AccumulatedResultGet(void)
{
    return (adc_accumulate_t)(ADC0.RESULT);
}

uint8_t ADC0_ResolutionGet(void)
{
    return ((ADC0.COMMAND & ADC_MODE_gm) == ADC_MODE_SINGLE_8BIT_gc) ? ADC_RESOLUTION_8BIT : ADC_RESOLUTION_10BIT;
}

void ADC0_AutoTriggerEnable(void)
{
    ADC0.COMMAND = (ADC0.COMMAND & ~ADC_START_gm) | (ADC_START_gm & ADC_START_EVENT_TRIGGER_gc);
}

void ADC0_AutoTriggerDisable(void)
{
   ADC0.COMMAND &= ~ADC_START_EVENT_TRIGGER_gc;
}

void ADC0_AutoTriggerSourceSet(adc_trigger_source_t triggerSource)
{
    ADC0.COMMAND = (uint8_t)(((ADC0.COMMAND & ~ADC_START_gm) | (ADC_START_gm & (uint8_t)triggerSource)));
}

void ADC0_ContinuousConversionEnable(void)
{
    ADC0.CTRLF |= ADC_FREERUN_bm;
}

void ADC0_ContinuousConversionDisable(void)
{
    ADC0.CTRLF &= ~ADC_FREERUN_bm;
}

void ADC0_ResultReadyInterruptEnable(void)
{
    ADC0.INTCTRL |= ADC_RESRDY_bm;
}

void ADC0_ResultReadyInterruptDisable(void)
{
    ADC0.INTCTRL &= ~ADC_RESRDY_bm;
}

void ADC0_ConversionDoneInterruptEnable(void)
{
    ADC0.INTCTRL |= ADC_SAMPRDY_bm;
}

void ADC0_ConversionDoneInterruptDisable(void)
{
    ADC0.INTCTRL &= ~ADC_SAMPRDY_bm;
}

void ADC0_ThresholdInterruptEnable(void)
{
    ADC0.INTCTRL |= ADC_WCMP_bm;
}

void ADC0_ThresholdInterruptDisable(void)
{
    ADC0.INTCTRL &= ~ADC_WCMP_bm;
}

void ADC0_ResultOverwriteInterruptEnable(void)
{
    ADC0.INTCTRL |= ADC_RESOVR_bm;
}

void ADC0_ResultOverwriteInterruptDisable(void)
{
    ADC0.INTCTRL &= ~ADC_RESOVR_bm;
}

void ADC0_SampleOverwriteInterruptEnable(void)
{
    ADC0.INTCTRL |= ADC_SAMPOVR_bm;
}

void ADC0_SampleOverwriteInterruptDisable(void)
{
   ADC0.INTCTRL &= ~ADC_SAMPOVR_bm;
}

void ADC0_TriggerOverrunInterruptEnable(void)
{
    ADC0.INTCTRL |= ADC_TRIGOVR_bm;
}

void ADC0_TriggerOverrunInterruptDisable(void)
{
    ADC0.INTCTRL &= ~ADC_TRIGOVR_bm;
}

/* cppcheck-suppress misra-c2012-2.7 */
/* cppcheck-suppress misra-c2012-8.2 */
/* cppcheck-suppress misra-c2012-8.4 */
/* cppcheck-suppress misra-c2012-8.6 */
ISR(ADC0_RESRDY_vect)
{
    //Check for result ready interrupt flag
    if(ADC_BIT_CLEAR != (((uint16_t)ADC0.INTFLAGS) & ((uint16_t)ADC_RESRDY_bm))) 
    {
        // Clear the RESRDY Flag
        ADC0.INTFLAGS = (uint8_t)ADC_RESRDY_bm;
        if (NULL != ADC0_ResultReadyCallback)
        {
            ADC0_ResultReadyCallback();
        }
    }   
    //Check for WCMP interrupt flag
    if(ADC_BIT_CLEAR != (((uint16_t)ADC0.INTFLAGS) & ((uint16_t)ADC_WCMP_bm)))
    {
        //Clear the WCMP interrupt flag
        ADC0.INTFLAGS = (uint8_t)ADC_WCMP_bm;
        if(ADC0_ThresholdCallback != NULL)
        {
            ADC0_ThresholdCallback();
        }
    }

}

/* cppcheck-suppress misra-c2012-2.7 */
/* cppcheck-suppress misra-c2012-8.2 */
/* cppcheck-suppress misra-c2012-8.4 */
/* cppcheck-suppress misra-c2012-8.6 */
ISR(ADC0_SAMPRDY_vect)
{
    //Check for sample Ready interrupt flag
    if(ADC_BIT_CLEAR != (((uint16_t)ADC0.INTFLAGS) & ((uint16_t)ADC_SAMPRDY_bm)))
    {    
        //Clear the SAMPRDY interrupt flag
        ADC0.INTFLAGS = (uint8_t)ADC_SAMPRDY_bm;
        if(NULL != ADC0_ConversionDoneCallback)
        {
            ADC0_ConversionDoneCallback();
        }
    }
    //Check for WCMP interrupt flag
    if(ADC_BIT_CLEAR != (((uint16_t)ADC0.INTFLAGS) & ((uint16_t)ADC_WCMP_bm)))
    {
        //Clear the WCMP interrupt flag
        ADC0.INTFLAGS = (uint8_t)ADC_WCMP_bm;
        if(NULL != ADC0_ThresholdCallback)
        {
            ADC0_ThresholdCallback();
        }
    }

}

/* cppcheck-suppress misra-c2012-2.7 */
/* cppcheck-suppress misra-c2012-8.2 */
/* cppcheck-suppress misra-c2012-8.4 */
/* cppcheck-suppress misra-c2012-8.6 */
ISR(ADC0_ERROR_vect)
{
    //Check for trigger overrun flag
    if(ADC_BIT_CLEAR != (((uint16_t)ADC0.INTFLAGS) & ((uint16_t)ADC_TRIGOVR_bm)))    
    {
        //Clear the TRIGOVR interrupt flag
        ADC0.INTFLAGS = (uint8_t)ADC_TRIGOVR_bm;
        if (NULL != ADC0_TriggerOverrunCallback)
        {
            ADC0_TriggerOverrunCallback();
        }
    }
    //Check for sample Overwrite flag
    if(ADC_BIT_CLEAR != (((uint16_t)ADC0.INTFLAGS) & ((uint16_t)ADC_SAMPOVR_bm)))
    {
        //Clear the interrupt flag
        ADC0.INTFLAGS = (uint8_t)ADC_SAMPOVR_bm;
        if (NULL != ADC0_SampleOverwriteCallback)
        {
            ADC0_SampleOverwriteCallback();
        }
    }
    //Check for result over write flag
    if(ADC_BIT_CLEAR != (((uint16_t)ADC0.INTFLAGS) & ((uint16_t)ADC_RESOVR_bm)))
    {
        //Clear the interrupt flag
        ADC0.INTFLAGS = (uint8_t)ADC_RESOVR_bm;
        if(NULL != ADC0_ResultOverwriteCallback)
        {
            ADC0_ResultOverwriteCallback();
        }
    }

}

void ADC0_ResultReadyCallbackRegister(void (*callback)(void))
{
    ADC0_ResultReadyCallback = callback;
}

void ADC0_ConversionDoneCallbackRegister(void (*callback)(void))
{
    ADC0_ConversionDoneCallback = callback;
}

void ADC0_ThresholdCallbackRegister(void (*callback)(void))
{
    ADC0_ThresholdCallback = callback;
}

void ADC0_ResultOverwriteCallbackRegister(void (*callback)(void))
{
    ADC0_ResultOverwriteCallback = callback;
}

void ADC0_SampleOverwriteCallbackRegister(void (*callback)(void))
{
    ADC0_SampleOverwriteCallback = callback;
}

void ADC0_TriggerOverrunCallbackRegister(void (*callback)(void))
{
    ADC0_TriggerOverrunCallback = callback;
}

bool ADC0_IsResultReadyInterruptFlagSet(void)
{
    return (bool)(ADC0.INTFLAGS & ADC_RESRDY_bm);
}

bool ADC0_IsConversionDoneInterruptFlagSet(void)
{
    return (bool)(ADC0.INTFLAGS & ADC_SAMPRDY_bm);
}

bool ADC0_IsThresholdInterruptFlagSet(void)
{
    return (bool)(ADC0.INTFLAGS & ADC_WCMP_bm);
}

bool ADC0_IsResultOverwriteInterruptFlagSet(void)
{
    return (bool)(ADC0.INTFLAGS & ADC_RESOVR_bm);
}

bool ADC0_IsSampleOverwriteInterruptFlagSet(void)
{
    return (bool)(ADC0.INTFLAGS & ADC_SAMPOVR_bm);
}

bool ADC0_IsTriggerOverrunInterruptFlagSet(void)
{
    return (bool)(ADC0.INTFLAGS & ADC_TRIGOVR_bm);
}

void ADC0_ResultReadyInterruptFlagClear(void)
{
    ADC0.INTFLAGS = (uint8_t)ADC_RESRDY_bm;
}

void ADC0_ConversionDoneInterruptFlagClear(void)
{
    ADC0.INTFLAGS = (uint8_t)ADC_SAMPRDY_bm;
}

void ADC0_ThresholdInterruptFlagClear(void)
{
    ADC0.INTFLAGS = (uint8_t)ADC_WCMP_bm;
}

void ADC0_ResultOverwriteInterruptFlagClear(void)
{
    ADC0.INTFLAGS = (uint8_t)ADC_RESOVR_bm;
}

void ADC0_SampleOverwriteInterruptFlagClear(void)
{
    ADC0.INTFLAGS = (uint8_t)ADC_SAMPOVR_bm;
}

void ADC0_TriggerOverrunInterruptFlagClear(void)
{
    ADC0.INTFLAGS = (uint8_t)ADC_TRIGOVR_bm;
}