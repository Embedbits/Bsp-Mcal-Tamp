/**
 * \author Mr.Nobody
 * \file Tamp_Reg.h
 * \ingroup Tamp
 * \brief Tamp module Reg component header file.
 *
 * This component contains functionality for register operations. It is private to the
 * module (the register access is not shared with other modules). Register and bit field
 * names match the CMSIS device headers of STM32H7. Three variants:
 * - the tamper part of the older RTC (STM32H72x / H73x / H742 .. H757): RTC_TAMPCR (RTC_TAFCR on
 *   STM32H72x / H73x) holds the enable, trigger, filter, interrupt and no-erase bits of TAMP1 ..
 *   TAMP3 (not contiguous), the flags are in RTC_ISR (cleared by writing 0), the backup registers
 *   are RTC_BKPxR;
 * - the TAMP of STM32H7A3 / H7B0 / H7B3 and of STM32H7R / STM32H7S: TAMP_CR1 / CR2 / FLTCR / ATCR1 /
 *   IER / SR / SCR with one bit per tamper at the position of the tamper (TAMP_CR3 only on
 *   STM32H7R / STM32H7S), the backup registers TAMP_BKPxR.
 * The bits of an external tamper come from \ref Tamp_Reg_Get_ExtBits, the status mask of the
 * module has the layout of TAMP_SR on every variant (\ref Tamp_Reg_Get_Status).
 *
 */

#ifndef TAMP_REG_TAMP_REG_H
#define TAMP_REG_TAMP_REG_H

#ifdef __cplusplus
extern "C" {
#endif

/* ============================= INCLUDES =================================== */
#include "Tamp_Types.h"                     /* Module types definition        */
#include "Gpio_Types.h"                     /* gpio_PortId_t / gpio_PinId_t   */
#include "Stm32.h"                          /* TAMP / RTC bit definitions     */
/* ============================= TYPEDEFS =================================== */

/** \brief List of tamper registers accessed by the module. */
typedef enum
{
#if defined(TAMP_LINE_RTC_TAMPER)
    TAMP_REG_TAMPCR   = 0u, /**< RTC tamper configuration register (RTC_TAMPCR / RTC_TAFCR) */
    TAMP_REG_ISR          , /**< RTC initialization and status register (tamper flags)      */
#else
    TAMP_REG_CR1      = 0u, /**< TAMP control register 1 (per-tamper enable)                 */
    TAMP_REG_CR2          , /**< TAMP control register 2 (trigger, mask, no-erase)           */
#if defined(TAMP_LINE_HAS_EXT_4_8)
    TAMP_REG_CR3          , /**< TAMP control register 3 (internal tamper potential mode)    */
#endif
    TAMP_REG_FLTCR        , /**< TAMP filter control register                                */
    TAMP_REG_ATCR1        , /**< TAMP active tamper control register 1                       */
    TAMP_REG_IER          , /**< TAMP interrupt enable register                              */
    TAMP_REG_SR           , /**< TAMP status register                                        */
    TAMP_REG_SCR          , /**< TAMP status clear register                                  */
#endif /* TAMP_LINE_RTC_TAMPER */
    TAMP_REG_CNT            /**< Count of available tamper registers                         */
}   tamp_RegId_t;


/** \brief Which TAMP_OR bit field (if any) a pin item requires (STM32H7 has none: every pin is fixed). */
typedef enum
{
    TAMP_OR_FIELD_NONE     = 0u  /**< Fixed pin, no TAMP_OR field to write */
}   tamp_OrField_t;


/** \brief One row of the input pin lookup table: GPIO location + TAMP_OR consequence. */
typedef struct
{
    tamp_InputPin_t PinItem;  /**< The enum item this row describes       */
    gpio_PortId_t   GpioPort; /**< GPIO port of the pin                   */
    gpio_PinId_t    GpioPin;  /**< GPIO pin number                        */
    tamp_OrField_t  OrField;  /**< TAMP_OR field this pin choice requires */
    uint8_t         OrValue;  /**< Value the field must be set to         */
}   tamp_InputPinInfo_t;


/** \brief One row of the output pin lookup table (same shape as \ref tamp_InputPinInfo_t). */
typedef struct
{
    tamp_OutputPin_t PinItem;
    gpio_PortId_t    GpioPort;
    gpio_PinId_t     GpioPin;
    tamp_OrField_t   OrField;
    uint8_t          OrValue;
}   tamp_OutputPinInfo_t;


/** \brief Bits of one external tamper in the registers of the variant. */
typedef struct
{
    uint32_t EnableMask;  /**< TAMPxE in \ref TAMP_REG_ENABLE                                 */
    uint32_t TriggerMask; /**< TAMPxTRG in \ref TAMP_REG_CONFIG                               */
    uint32_t NoEraseMask; /**< TAMPxNOERASE in \ref TAMP_REG_CONFIG                           */
    uint32_t ActiveMask;  /**< TAMPxAM in TAMP_ATCR1 (0: no active mode on the variant)        */
    uint32_t StatusMask;  /**< Bit of the tamper in the status mask of the module (TAMP_SR) */
}   tamp_ExtBits_t;

/* ========================= SYMBOLIC CONSTANTS ============================= */

/** Number of backup registers (TAMP_BKP0R .. TAMP_BKP31R, the older RTC RTC_BKP0R .. RTC_BKP31R) */
#define TAMP_REG_BACKUP_REG_CNT               ( 32u )

/**
 * \brief Register roles and fields of the variants: the register of the enable bits, of the
 *        trigger / no-erase bits, of the filter fields and of the interrupt enable bits, the
 *        interrupt enable written by \ref Tamp_Init (the interrupt of TAMP1).
 */
#if defined(TAMP_LINE_RTC_TAMPER)
#define TAMP_REG_ENABLE                       ( TAMP_REG_TAMPCR )
#define TAMP_REG_CONFIG                       ( TAMP_REG_TAMPCR )
#define TAMP_REG_FILTER                       ( TAMP_REG_TAMPCR )
#define TAMP_REG_IRQ                          ( TAMP_REG_TAMPCR )
#define TAMP_FILTER_FREQ_POS                  ( RTC_TAMPCR_TAMPFREQ_Pos )
#define TAMP_FILTER_FREQ_MSK                  ( RTC_TAMPCR_TAMPFREQ )
#define TAMP_FILTER_FLT_POS                   ( RTC_TAMPCR_TAMPFLT_Pos )
#define TAMP_FILTER_FLT_MSK                   ( RTC_TAMPCR_TAMPFLT )
#define TAMP_FILTER_PRCH_POS                  ( RTC_TAMPCR_TAMPPRCH_Pos )
#define TAMP_FILTER_PRCH_MSK                  ( RTC_TAMPCR_TAMPPRCH )
#define TAMP_IRQ_INIT_MASK                    ( RTC_TAMPCR_TAMP1IE )
#define TAMP_ENABLE_ALL_MASK                  ( RTC_TAMPCR_TAMP1E | RTC_TAMPCR_TAMP2E | RTC_TAMPCR_TAMP3E )
#define TAMP_IRQ_ALL_MASK                     ( RTC_TAMPCR_TAMPIE | RTC_TAMPCR_TAMP1IE | \
                                                RTC_TAMPCR_TAMP2IE | RTC_TAMPCR_TAMP3IE )
#else
#define TAMP_REG_ENABLE                       ( TAMP_REG_CR1 )
#define TAMP_REG_CONFIG                       ( TAMP_REG_CR2 )
#define TAMP_REG_FILTER                       ( TAMP_REG_FLTCR )
#define TAMP_REG_IRQ                          ( TAMP_REG_IER )
#define TAMP_FILTER_FREQ_POS                  ( TAMP_FLTCR_TAMPFREQ_Pos )
#define TAMP_FILTER_FREQ_MSK                  ( TAMP_FLTCR_TAMPFREQ )
#define TAMP_FILTER_FLT_POS                   ( TAMP_FLTCR_TAMPFLT_Pos )
#define TAMP_FILTER_FLT_MSK                   ( TAMP_FLTCR_TAMPFLT )
#define TAMP_FILTER_PRCH_POS                  ( TAMP_FLTCR_TAMPPRCH_Pos )
#define TAMP_FILTER_PRCH_MSK                  ( TAMP_FLTCR_TAMPPRCH )
#define TAMP_IRQ_INIT_MASK                    ( TAMP_IER_TAMP1IE )
#define TAMP_ENABLE_ALL_MASK                  ( 0xFFFFFFFFu )
#define TAMP_IRQ_ALL_MASK                     ( 0xFFFFFFFFu )
#endif /* TAMP_LINE_RTC_TAMPER */

/* ========================= EXPORTED MACROS ================================ */

/* ========================= EXPORTED VARIABLES ============================= */

/* ======================== EXPORTED FUNCTIONS ============================== */

/* ---------------------------- Generic accessors --------------------------- */

void                        Tamp_Set_RegBit             ( tamp_RegId_t regId, uint32_t bitMask );
void                        Tamp_Reset_RegBit           ( tamp_RegId_t regId, uint32_t bitMask );
uint32_t                    Tamp_Get_RegBit             ( tamp_RegId_t regId, uint32_t bitMask );

void                        Tamp_Set_RegVal             ( tamp_RegId_t regId, uint32_t regMask, uint32_t regValue );
uint32_t                    Tamp_Get_RegVal             ( tamp_RegId_t regId, uint32_t regMask );

/* ------------------------- Tamper bits and status -------------------------- */

const tamp_ExtBits_t *      Tamp_Reg_Get_ExtBits        ( tamp_ExternalId_t tamperId );
tamp_TamperMask_t           Tamp_Reg_Get_Status         ( void );
void                        Tamp_Reg_Set_StatusClear    ( tamp_TamperMask_t tamperMask );

/* ----------------------------- Backup registers ---------------------------- */

void                        Tamp_Reg_Set_BackupReg      ( tamp_BackupIndex_t index, tamp_BackupData_t data );
tamp_BackupData_t           Tamp_Reg_Get_BackupReg      ( tamp_BackupIndex_t index );

/* ----------------------------- Pin lookup tables ---------------------------- */

tamp_RequestState_t         Tamp_Reg_Get_InputPinInfo   ( tamp_InputPin_t pinItem,
                                                          const tamp_InputPinInfo_t * * const info );
tamp_RequestState_t         Tamp_Reg_Get_OutputPinInfo  ( tamp_OutputPin_t pinItem,
                                                          const tamp_OutputPinInfo_t * * const info );

#ifdef __cplusplus
}
#endif

#endif /* TAMP_REG_TAMP_REG_H */
