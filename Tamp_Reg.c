/**
 * \author Mr.Nobody
 * \file Tamp_Reg.c
 * \ingroup Tamp
 * \brief Tamp module Reg component functionality.
 *
 * Register access of the module: generic accessors (bounds checked register ID), the bits of
 * every external tamper, the status read / clear in the layout of TAMP_SR, the backup register
 * accessors and the pin lookup tables (GPIO location of every \ref tamp_InputPin_t /
 * \ref tamp_OutputPin_t item). The masks come from the CMSIS device headers of STM32H7.
 *
 * The older RTC keeps the tamper flags in RTC_ISR together with the INIT bit of the calendar and
 * the RTC event flags (all cleared by writing 0, a written 1 has no effect): a flag is cleared by
 * a write of 0 to its bit only and of the current INIT state, never by a read-modify-write that
 * could clear a flag set by the hardware between the read and the write (RM0433 / RM0399 /
 * RM0468 RTC_ISR).
 *
 */
/* ============================== INCLUDES ================================== */
#include "Tamp_Reg.h"                       /* Self include                   */
#include "Tamp_Types.h"                     /* Module types definitions       */
#include "Stm32.h"                          /* TAMP registers definition      */
/* ============================== TYPEDEFS ================================== */

/** \brief Physical address of a tamper register, referenced through its enumeration id. */
typedef struct
{
    tamp_RegId_t         RegId;   /**< Peripheral register ID      */
    volatile uint32_t * RegAddr; /**< Peripheral register address */
}   tamp_RegList_t;

/* ========================== SYMBOLIC CONSTANTS ============================ */

/** \brief Register value without any bit set */
#define TAMP_REG_BITS_CLEAR             ( 0u )

/** \brief Register value with every bit set (the older RTC: no flag of RTC_ISR is cleared by it) */
#define TAMP_REG_ALL_BITS               ( 0xFFFFFFFFu )

/** \brief The first backup register of the variant (the backup registers are contiguous) */
#if defined(TAMP_LINE_RTC_TAMPER)
#define TAMP_REG_BACKUP_FIRST           ( &( RTC->BKP0R ) )
#else
#define TAMP_REG_BACKUP_FIRST           ( &( TAMP->BKP0R ) )
#endif

/** \brief The tamper configuration register of the older RTC (named RTC_TAFCR on STM32H72x / H73x) */
#if defined(RTC_TAFCR_TAMP1E)
#define TAMP_REG_RTC_TAMPCR             ( &( RTC->TAFCR ) )
#else
#define TAMP_REG_RTC_TAMPCR             ( &( RTC->TAMPCR ) )
#endif

/** \brief The no-erase (potential mode) bits of TAMP_CR2 (named TAMPxPOM on STM32H7R / STM32H7S) */
#if defined(TAMP_CR2_TAMP1POM)
#define TAMP_REG_CR2_NOER_1             ( TAMP_CR2_TAMP1POM )
#define TAMP_REG_CR2_NOER_2             ( TAMP_CR2_TAMP2POM )
#define TAMP_REG_CR2_NOER_3             ( TAMP_CR2_TAMP3POM )
#define TAMP_REG_CR2_NOER_4             ( TAMP_CR2_TAMP4POM )
#define TAMP_REG_CR2_NOER_5             ( TAMP_CR2_TAMP5POM )
#define TAMP_REG_CR2_NOER_6             ( TAMP_CR2_TAMP6POM )
#define TAMP_REG_CR2_NOER_7             ( TAMP_CR2_TAMP7POM )
#define TAMP_REG_CR2_NOER_8             ( TAMP_CR2_TAMP8POM )
#elif defined(TAMP_CR2_TAMP1NOERASE)
#define TAMP_REG_CR2_NOER_1             ( TAMP_CR2_TAMP1NOERASE )
#define TAMP_REG_CR2_NOER_2             ( TAMP_CR2_TAMP2NOERASE )
#define TAMP_REG_CR2_NOER_3             ( TAMP_CR2_TAMP3NOERASE )
#endif

/** \brief Tamper flags of RTC_ISR (the older RTC) and the bits of the same tampers in the status mask */
#define TAMP_REG_ISR_FLAG_MASK          ( RTC_ISR_TAMP1F | RTC_ISR_TAMP2F | RTC_ISR_TAMP3F )
#define TAMP_REG_STATUS_EXT_1           ( 0x1u )
#define TAMP_REG_STATUS_EXT_2           ( 0x2u )
#define TAMP_REG_STATUS_EXT_3           ( 0x4u )

/* ========================== LOCAL VARIABLES ============================== */

/** \brief Tamper register addresses, referenced through their enumeration id. */
static const tamp_RegList_t tamp_RegList[] =
{
#if defined(TAMP_LINE_RTC_TAMPER)
    { .RegId = TAMP_REG_TAMPCR  , .RegAddr = TAMP_REG_RTC_TAMPCR },
    { .RegId = TAMP_REG_ISR     , .RegAddr = &(RTC->ISR       )  },
#else
    { .RegId = TAMP_REG_CR1     , .RegAddr = &(TAMP->CR1      )  },
    { .RegId = TAMP_REG_CR2     , .RegAddr = &(TAMP->CR2      )  },
#if defined(TAMP_LINE_HAS_EXT_4_8)
    { .RegId = TAMP_REG_CR3     , .RegAddr = &(TAMP->CR3      )  },
#endif
    { .RegId = TAMP_REG_FLTCR   , .RegAddr = &(TAMP->FLTCR    )  },
    { .RegId = TAMP_REG_ATCR1   , .RegAddr = &(TAMP->ATCR1    )  },
    { .RegId = TAMP_REG_IER     , .RegAddr = &(TAMP->IER      )  },
    { .RegId = TAMP_REG_SR      , .RegAddr = &(TAMP->SR       )  },
    { .RegId = TAMP_REG_SCR     , .RegAddr = &(TAMP->SCR      )  },
#endif /* TAMP_LINE_RTC_TAMPER */
};

_Static_assert( (sizeof(tamp_RegList) / sizeof(tamp_RegList_t)) == TAMP_REG_CNT,
                "Tamp_Reg: tamp_RegList has incorrect size." );

/** \brief Bits of the external tampers, indexed by \ref tamp_ExternalId_t. */
static const tamp_ExtBits_t tamp_ExtBitsList[ TAMP_EXT_CNT ] =
{
#if defined(TAMP_LINE_RTC_TAMPER)
    { RTC_TAMPCR_TAMP1E, RTC_TAMPCR_TAMP1TRG, RTC_TAMPCR_TAMP1NOERASE, TAMP_REG_BITS_CLEAR, TAMP_REG_STATUS_EXT_1 },
    { RTC_TAMPCR_TAMP2E, RTC_TAMPCR_TAMP2TRG, RTC_TAMPCR_TAMP2NOERASE, TAMP_REG_BITS_CLEAR, TAMP_REG_STATUS_EXT_2 },
    { RTC_TAMPCR_TAMP3E, RTC_TAMPCR_TAMP3TRG, RTC_TAMPCR_TAMP3NOERASE, TAMP_REG_BITS_CLEAR, TAMP_REG_STATUS_EXT_3 },
#else
    { TAMP_CR1_TAMP1E, TAMP_CR2_TAMP1TRG, TAMP_REG_CR2_NOER_1, TAMP_ATCR1_TAMP1AM, TAMP_SR_TAMP1F },
    { TAMP_CR1_TAMP2E, TAMP_CR2_TAMP2TRG, TAMP_REG_CR2_NOER_2, TAMP_ATCR1_TAMP2AM, TAMP_SR_TAMP2F },
    { TAMP_CR1_TAMP3E, TAMP_CR2_TAMP3TRG, TAMP_REG_CR2_NOER_3, TAMP_ATCR1_TAMP3AM, TAMP_SR_TAMP3F },
#if defined(TAMP_LINE_HAS_EXT_4_8)
    { TAMP_CR1_TAMP4E, TAMP_CR2_TAMP4TRG, TAMP_REG_CR2_NOER_4, TAMP_ATCR1_TAMP4AM, TAMP_SR_TAMP4F },
    { TAMP_CR1_TAMP5E, TAMP_CR2_TAMP5TRG, TAMP_REG_CR2_NOER_5, TAMP_ATCR1_TAMP5AM, TAMP_SR_TAMP5F },
    { TAMP_CR1_TAMP6E, TAMP_CR2_TAMP6TRG, TAMP_REG_CR2_NOER_6, TAMP_ATCR1_TAMP6AM, TAMP_SR_TAMP6F },
    { TAMP_CR1_TAMP7E, TAMP_CR2_TAMP7TRG, TAMP_REG_CR2_NOER_7, TAMP_ATCR1_TAMP7AM, TAMP_SR_TAMP7F },
    { TAMP_CR1_TAMP8E, TAMP_CR2_TAMP8TRG, TAMP_REG_CR2_NOER_8, TAMP_ATCR1_TAMP8AM, TAMP_SR_TAMP8F },
#endif
#endif /* TAMP_LINE_RTC_TAMPER */
};

/** \brief Input pin lookup table, one row per \ref tamp_InputPin_t enumerator (CubeMX database). */
static const tamp_InputPinInfo_t tamp_InputPinList[] =
{
#if defined(TAMP_LINE_HAS_EXT_4_8)
    { TAMP_IN1_PIN_PC13, GPIO_PORT_C, GPIO_PIN_ID_13, TAMP_OR_FIELD_NONE, 0u },
    { TAMP_IN2_PIN_PB9 , GPIO_PORT_B, GPIO_PIN_ID_9 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_IN3_PIN_PE1 , GPIO_PORT_E, GPIO_PIN_ID_1 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_IN4_PIN_PE0 , GPIO_PORT_E, GPIO_PIN_ID_0 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_IN5_PIN_PD5 , GPIO_PORT_D, GPIO_PIN_ID_5 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_IN6_PIN_PD4 , GPIO_PORT_D, GPIO_PIN_ID_4 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_IN7_PIN_PC1 , GPIO_PORT_C, GPIO_PIN_ID_1 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_IN8_PIN_PD10, GPIO_PORT_D, GPIO_PIN_ID_10, TAMP_OR_FIELD_NONE, 0u },
#else
    { TAMP_IN1_PIN_PC13, GPIO_PORT_C, GPIO_PIN_ID_13, TAMP_OR_FIELD_NONE, 0u },
#if defined(TAMP_LINE_HAS_IN2_PI8)
    { TAMP_IN2_PIN_PI8 , GPIO_PORT_I, GPIO_PIN_ID_8 , TAMP_OR_FIELD_NONE, 0u },
#endif
    { TAMP_IN3_PIN_PC1 , GPIO_PORT_C, GPIO_PIN_ID_1 , TAMP_OR_FIELD_NONE, 0u },
#endif /* TAMP_LINE_HAS_EXT_4_8 */
};

#if defined(TAMP_LINE_HAS_EXT_4_8)
/** \brief Output pin lookup table, one row per \ref tamp_OutputPin_t enumerator (CubeMX database). */
static const tamp_OutputPinInfo_t tamp_OutputPinList[] =
{
    { TAMP_OUT1_PIN_PB9 , GPIO_PORT_B, GPIO_PIN_ID_9 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_OUT2_PIN_PC13, GPIO_PORT_C, GPIO_PIN_ID_13, TAMP_OR_FIELD_NONE, 0u },
    { TAMP_OUT3_PIN_PD4 , GPIO_PORT_D, GPIO_PIN_ID_4 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_OUT4_PIN_PD5 , GPIO_PORT_D, GPIO_PIN_ID_5 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_OUT5_PIN_PE0 , GPIO_PORT_E, GPIO_PIN_ID_0 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_OUT6_PIN_PE1 , GPIO_PORT_E, GPIO_PIN_ID_1 , TAMP_OR_FIELD_NONE, 0u },
    { TAMP_OUT7_PIN_PD10, GPIO_PORT_D, GPIO_PIN_ID_10, TAMP_OR_FIELD_NONE, 0u },
    { TAMP_OUT8_PIN_PC1 , GPIO_PORT_C, GPIO_PIN_ID_1 , TAMP_OR_FIELD_NONE, 0u },
};
#endif /* TAMP_LINE_HAS_EXT_4_8 */

/* ========================= EXPORTED FUNCTIONS ============================= */

/**
 * \brief Sets the register bit with given mask.
 *
 * \param regId   [in]: Tamper register ID
 * \param bitMask [in]: Mask to apply to the register
 */
void Tamp_Set_RegBit( tamp_RegId_t regId, uint32_t bitMask )
{
    if( TAMP_REG_CNT > regId )
    {
        *tamp_RegList[regId].RegAddr |= bitMask;
    }
    else
    {
        /* Invalid register ID, no action required */
    }
}


/**
 * \brief Resets the register bit with given mask.
 *
 * \param regId   [in]: Tamper register ID
 * \param bitMask [in]: Mask to apply to the register
 */
void Tamp_Reset_RegBit( tamp_RegId_t regId, uint32_t bitMask )
{
    if( TAMP_REG_CNT > regId )
    {
        *tamp_RegList[regId].RegAddr &= ~bitMask;
    }
    else
    {
        /* Invalid register ID, no action required */
    }
}


/**
 * \brief Gets the register bit value with given mask.
 *
 * \param regId   [in]: Tamper register ID
 * \param bitMask [in]: Mask to apply to the register
 * \return Register bit value with applied mask, no bit set for invalid register ID
 */
uint32_t Tamp_Get_RegBit( tamp_RegId_t regId, uint32_t bitMask )
{
    uint32_t retValue = TAMP_REG_BITS_CLEAR;

    if( TAMP_REG_CNT > regId )
    {
        retValue = ( *tamp_RegList[regId].RegAddr & bitMask );
    }
    else
    {
        /* Invalid register ID, no bit is set */
        retValue = TAMP_REG_BITS_CLEAR;
    }

    return ( retValue );
}


/**
 * \brief Updates the register value with given mask and value.
 *
 * \param regId    [in]: Tamper register ID
 * \param regMask  [in]: Mask to apply to the register
 * \param regValue [in]: Value to set in the register
 */
void Tamp_Set_RegVal( tamp_RegId_t regId, uint32_t regMask, uint32_t regValue )
{
    if( TAMP_REG_CNT > regId )
    {
        *tamp_RegList[regId].RegAddr = ( ( *tamp_RegList[regId].RegAddr & ~regMask ) |
                                         ( regValue & regMask ) );
    }
    else
    {
        /* Invalid register ID, no action required */
    }
}


/**
 * \brief Gets the register value with given mask.
 *
 * \param regId   [in]: Tamper register ID
 * \param regMask [in]: Mask to apply to the register
 * \return Register value with applied mask, no bit set for invalid register ID
 */
uint32_t Tamp_Get_RegVal( tamp_RegId_t regId, uint32_t regMask )
{
    uint32_t retValue = TAMP_REG_BITS_CLEAR;

    if( TAMP_REG_CNT > regId )
    {
        retValue = ( *tamp_RegList[regId].RegAddr & regMask );
    }
    else
    {
        /* Invalid register ID, no bit is set */
        retValue = TAMP_REG_BITS_CLEAR;
    }

    return ( retValue );
}


/**
 * \brief Returns the bits of an external tamper in the registers of the variant.
 *
 * \param tamperId [in]: External tamper
 * \return Row of the bit table, \ref TAMP_NULL_PTR for an invalid tamper
 */
const tamp_ExtBits_t * Tamp_Reg_Get_ExtBits( tamp_ExternalId_t tamperId )
{
    const tamp_ExtBits_t * retBits = TAMP_NULL_PTR;

    if( TAMP_EXT_CNT > tamperId )
    {
        retBits = &tamp_ExtBitsList[tamperId];
    }
    else
    {
        /* Invalid tamper, no row */
        retBits = TAMP_NULL_PTR;
    }

    return ( retBits );
}


/**
 * \brief Reads the tamper event flags in the layout of TAMP_SR (bit x - 1: TAMPx, bit 16 + y - 1: ITAMPy).
 *
 * \return Mask of the pending tamper events (the older RTC: TAMP1F .. TAMP3F of RTC_ISR)
 */
tamp_TamperMask_t Tamp_Reg_Get_Status( void )
{
    tamp_TamperMask_t retMask = (tamp_TamperMask_t)TAMP_REG_BITS_CLEAR;

#if defined(TAMP_LINE_RTC_TAMPER)
    const uint32_t flags = ( *tamp_RegList[TAMP_REG_ISR].RegAddr & TAMP_REG_ISR_FLAG_MASK );

    retMask = (tamp_TamperMask_t)( flags >> RTC_ISR_TAMP1F_Pos );
#else
    retMask = (tamp_TamperMask_t)( *tamp_RegList[TAMP_REG_SR].RegAddr );
#endif

    return ( retMask );
}


/**
 * \brief Clears tamper event flags given in the layout of TAMP_SR.
 *
 * TAMP_SCR: the clear bits have the positions of the flags of TAMP_SR. The older RTC: a write of 0
 * to the tamper flags of RTC_ISR, 1 to every other flag (no effect) and the current INIT state.
 *
 * \param tamperMask [in]: Mask of the events to clear
 */
void Tamp_Reg_Set_StatusClear( tamp_TamperMask_t tamperMask )
{
#if defined(TAMP_LINE_RTC_TAMPER)
    const uint32_t clearFlags = ( ( (uint32_t)tamperMask << RTC_ISR_TAMP1F_Pos ) & TAMP_REG_ISR_FLAG_MASK );
    const uint32_t initState  = ( *tamp_RegList[TAMP_REG_ISR].RegAddr & RTC_ISR_INIT );

    *tamp_RegList[TAMP_REG_ISR].RegAddr = ( ( TAMP_REG_ALL_BITS & ~( clearFlags | RTC_ISR_INIT ) ) | initState );
#else
    *tamp_RegList[TAMP_REG_SCR].RegAddr = (uint32_t)tamperMask;
#endif
}


/**
 * \brief Writes a backup register.
 *
 * \param index [in]: Backup register index, must be lower than \ref TAMP_REG_BACKUP_REG_CNT
 * \param data  [in]: Value to write
 */
void Tamp_Reg_Set_BackupReg( tamp_BackupIndex_t index, tamp_BackupData_t data )
{
    if( TAMP_REG_BACKUP_REG_CNT > index )
    {
        volatile uint32_t * const backupReg = TAMP_REG_BACKUP_FIRST;

        backupReg[index] = data;
    }
    else
    {
        /* Invalid backup register index, no action required */
    }
}


/**
 * \brief Reads a backup register.
 *
 * \param index [in]: Backup register index, must be lower than \ref TAMP_REG_BACKUP_REG_CNT
 * \return The backup register value, 0 for an invalid index
 */
tamp_BackupData_t Tamp_Reg_Get_BackupReg( tamp_BackupIndex_t index )
{
    tamp_BackupData_t retValue = (tamp_BackupData_t)TAMP_REG_BITS_CLEAR;

    if( TAMP_REG_BACKUP_REG_CNT > index )
    {
        const volatile uint32_t * const backupReg = TAMP_REG_BACKUP_FIRST;

        retValue = backupReg[index];
    }
    else
    {
        /* Invalid backup register index, 0 is returned */
        retValue = (tamp_BackupData_t)TAMP_REG_BITS_CLEAR;
    }

    return ( retValue );
}


/**
 * \brief Looks up the GPIO location of an input pin item.
 *
 * \param pinItem [in]:  Input pin enumerator (never \ref TAMP_IN_PIN_UNUSED)
 * \param info    [out]: Set to point at the matching table row
 * \return \ref TAMP_REQUEST_OK if found, \ref TAMP_REQUEST_ERROR otherwise (info untouched)
 */
tamp_RequestState_t Tamp_Reg_Get_InputPinInfo( tamp_InputPin_t pinItem, const tamp_InputPinInfo_t * * const info )
{
    tamp_RequestState_t retState  = TAMP_REQUEST_ERROR;
    const uint32_t       rowCnt   = (uint32_t)( sizeof(tamp_InputPinList) / sizeof(tamp_InputPinInfo_t) );

    if( TAMP_NULL_PTR != info )
    {
        for( uint32_t rowIdx = 0u; rowCnt > rowIdx; rowIdx++ )
        {
            if( pinItem == tamp_InputPinList[rowIdx].PinItem )
            {
                *info    = &tamp_InputPinList[rowIdx];
                retState = TAMP_REQUEST_OK;
            }
            else
            {
                /* Not this row, keep searching */
            }
        }
    }
    else
    {
        /* Invalid output pointer, no action required */
    }

    return ( retState );
}


/**
 * \brief Looks up the GPIO location of an output pin item (only STM32H7R / STM32H7S have TAMP_OUTx pins).
 *
 * \param pinItem [in]:  Output pin enumerator (never \ref TAMP_OUT_PIN_UNUSED)
 * \param info    [out]: Set to point at the matching table row
 * \return \ref TAMP_REQUEST_OK if found, \ref TAMP_REQUEST_ERROR otherwise (info untouched)
 */
tamp_RequestState_t Tamp_Reg_Get_OutputPinInfo( tamp_OutputPin_t pinItem,
                                                const tamp_OutputPinInfo_t * * const info )
{
    tamp_RequestState_t retState = TAMP_REQUEST_ERROR;

#if defined(TAMP_LINE_HAS_EXT_4_8)
    const uint32_t rowCnt = (uint32_t)( sizeof(tamp_OutputPinList) / sizeof(tamp_OutputPinInfo_t) );

    if( TAMP_NULL_PTR != info )
    {
        for( uint32_t rowIdx = 0u; rowCnt > rowIdx; rowIdx++ )
        {
            if( pinItem == tamp_OutputPinList[rowIdx].PinItem )
            {
                *info    = &tamp_OutputPinList[rowIdx];
                retState = TAMP_REQUEST_OK;
            }
            else
            {
                /* Not this row, keep searching */
            }
        }
    }
    else
    {
        /* Invalid output pointer, no action required */
    }
#else
    /* The variant has no TAMP_OUTx pin */
    (void)pinItem;
    (void)info;
    retState = TAMP_REQUEST_ERROR;
#endif /* TAMP_LINE_HAS_EXT_4_8 */

    return ( retState );
}

/* =========================== LOCAL FUNCTIONS ============================== */

/* =========================== INTERRUPT HANDLERS =========================== */

/* ================================ TASKS =================================== */
