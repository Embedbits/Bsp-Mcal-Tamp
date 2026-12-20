/**
 * \author Mr.Nobody
 * \file Tamp_Types.h
 * \ingroup Tamp
 * \brief Tamp module global types definition
 *
 * This file contains the types definitions used across the module and are
 * available for other modules through the Port file.
 *
 * Three variants of the tamper detection on STM32H7 (CMSIS device headers):
 * - the tamper part of the older RTC (STM32H72x / H73x / H742 .. H757, RM0468 / RM0433 / RM0399):
 *   RTC_TAMPCR with TAMP1 .. TAMP3, the flags in RTC_ISR, 32 backup registers RTC_BKPxR, no
 *   internal tamper, no active tamper;
 * - the TAMP of STM32H7A3 / H7B0 / H7B3 (RM0455): TAMP1 .. TAMP3, ITAMP1 .. ITAMP6 / ITAMP8, no
 *   TAMP_CR3 (the internal tampers are confirmed), 32 backup registers, no TAMP_OUTx pin;
 * - the TAMP of STM32H7R / STM32H7S (RM0477): TAMP1 .. TAMP8, TAMP_OUT1 .. TAMP_OUT8, the internal
 *   tampers of STM32H5 with TAMP_CR3, 32 backup registers.
 * None of them has the TrustZone backup areas (TAMP_SECCFGR) or the TAMP_OR pin remaps of STM32H5.
 *
 * Pin tables (external tamper input / active tamper output) come from the CubeMX database
 * (RTC_TAMPx / TAMP_INx / TAMP_OUTx signals of the MCU files, fixed pins without a GPIO_AF entry):
 * RTC_TAMP2 on PI8 exists on STM32H742 .. H757 and STM32H7A3 / H7A3xxQ / H7B0 / H7B3 / H7B3xxQ.
 *
 */

/**
 * \defgroup Tamp Tamp
 * \brief Tamp module
 */

#ifndef TAMP_TAMP_TYPES_H
#define TAMP_TAMP_TYPES_H
/* ============================== INCLUDES ================================== */
#include "stdint.h"                         /* Module types definition        */
/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Null pointer definition */
#define TAMP_NULL_PTR                        ( ( void* ) 0u )

/** Number of protected backup register areas (zone 1 / zone 2 / zone 3) */
#define TAMP_BACKUP_AREA_CNT                  ( 3u )

/**
 * \brief Composite device-line feature macros, defined once here (so every guard below is a
 *        single condition) instead of repeating the device-line OR list at every use.
 *
 * TAMP_LINE_RTC_TAMPER:   the tamper part of the older RTC (no TAMP peripheral).
 * TAMP_LINE_HAS_INTERNAL: lines with the TAMP peripheral and its internal tampers.
 * TAMP_LINE_HAS_EXT_4_8:  STM32H7R / STM32H7S (TAMP1 .. TAMP8, TAMP_OUTx pins, TAMP_CR3).
 * TAMP_LINE_HAS_IN2_PI8:  lines with the RTC_TAMP2 pin PI8.
 */
#if defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B0xxQ) || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ) || \
    defined(STM32H7R3xx)  || \
    defined(STM32H7R7xx)  || \
    defined(STM32H7S3xx)  || \
    defined(STM32H7S7xx)
#define TAMP_LINE_HAS_INTERNAL                 ( 1u )
#else
#define TAMP_LINE_RTC_TAMPER                   ( 1u )
#endif

#if defined(STM32H7R3xx) || \
    defined(STM32H7R7xx) || \
    defined(STM32H7S3xx) || \
    defined(STM32H7S7xx)
#define TAMP_LINE_HAS_EXT_4_8                  ( 1u )
#endif

#if defined(STM32H742xx)  || \
    defined(STM32H743xx)  || \
    defined(STM32H745xG)  || \
    defined(STM32H745xx)  || \
    defined(STM32H747xG)  || \
    defined(STM32H747xx)  || \
    defined(STM32H750xx)  || \
    defined(STM32H753xx)  || \
    defined(STM32H755xx)  || \
    defined(STM32H757xx)  || \
    defined(STM32H7A3xx)  || \
    defined(STM32H7A3xxQ) || \
    defined(STM32H7B0xx)  || \
    defined(STM32H7B3xx)  || \
    defined(STM32H7B3xxQ)
#define TAMP_LINE_HAS_IN2_PI8                  ( 1u )
#endif

/* ========================== EXPORTED MACROS =============================== */

/* ============================== TYPEDEFS ================================== */

/** \brief Type signaling major version of SW module */
typedef uint8_t tamp_MajorVersion_t;

/** \brief Type signaling minor version of SW module */
typedef uint8_t tamp_MinorVersion_t;

/** \brief Type signaling patch version of SW module */
typedef uint8_t tamp_PatchVersion_t;

/** \brief Type signaling actual version of SW module */
typedef struct
{
    tamp_MajorVersion_t Major; /**< Major version */
    tamp_MinorVersion_t Minor; /**< Minor version */
    tamp_PatchVersion_t Patch; /**< Patch version */
}   tamp_ModuleVersion_t;


/** Enumeration used to signal request processing state */
typedef enum
{
    TAMP_REQUEST_ERROR = 0u, /**< Processing request failed  */
    TAMP_REQUEST_OK          /**< Processing request succeed */
}   tamp_RequestState_t;


/** Function status enumeration */
typedef enum
{
    TAMP_FUNCTION_INACTIVE = 0u, /**< Function status is inactive */
    TAMP_FUNCTION_ACTIVE         /**< Function status is active   */
}   tamp_FunctionState_t;


/** Flag states enumeration */
typedef enum
{
    TAMP_FLAG_INACTIVE = 0u, /**< Inactive flag state */
    TAMP_FLAG_ACTIVE         /**< Active flag state   */
}   tamp_FlagState_t;


/** \brief Interrupt priority type definition */
typedef uint32_t tamp_IrqPrio_t;


/**
 * \brief External tamper input identification.
 *
 * TAMP_EXT_1 .. TAMP_EXT_8 map one to one to the hardware TAMPx inputs: TAMP1 .. TAMP3 on the
 * older RTC and on STM32H7A3 / H7B0 / H7B3, TAMP1 .. TAMP8 on STM32H7R / STM32H7S (the CMSIS
 * device headers, RM0433 / RM0399 / RM0468 RTC_TAMPCR, RM0455 / RM0477 TAMP_CR1).
 */
typedef enum
{
    TAMP_EXT_1 = 0u, /**< TAMP1 external tamper input                              */
    TAMP_EXT_2,      /**< TAMP2 external tamper input                              */
    TAMP_EXT_3,      /**< TAMP3 external tamper input                              */
#if defined(TAMP_LINE_HAS_EXT_4_8)
    TAMP_EXT_4,      /**< TAMP4 external tamper input                              */
    TAMP_EXT_5,      /**< TAMP5 external tamper input                              */
    TAMP_EXT_6,      /**< TAMP6 external tamper input                              */
    TAMP_EXT_7,      /**< TAMP7 external tamper input                              */
    TAMP_EXT_8,      /**< TAMP8 external tamper input                              */
#endif
    TAMP_EXT_CNT     /**< Count of available external tamper inputs on this device */
}   tamp_ExternalId_t;


/**
 * \brief External tamper input pin table.
 *
 * One enumerator per (TAMP input number, port, pin) combination present on the device line
 * (CubeMX database: RTC_TAMPx of the classic lines, TAMP_INx of STM32H7R / STM32H7S). The pins
 * are fixed, STM32H7 has no TAMP_OR remap: \ref Tamp_InitInputGpio takes the GPIO port / pin from
 * \ref Tamp_Reg_Get_InputPinInfo.
 */
typedef enum
{
#if defined(TAMP_LINE_HAS_EXT_4_8)
    TAMP_IN1_PIN_PC13 = 0u,     /**< TAMP_IN1 on PC13 (fixed)                                  */
    TAMP_IN2_PIN_PB9,           /**< TAMP_IN2 on PB9 (fixed)                                   */
    TAMP_IN3_PIN_PE1,           /**< TAMP_IN3 on PE1 (fixed)                                   */
    TAMP_IN4_PIN_PE0,           /**< TAMP_IN4 on PE0 (fixed)                                   */
    TAMP_IN5_PIN_PD5,           /**< TAMP_IN5 on PD5 (fixed)                                   */
    TAMP_IN6_PIN_PD4,           /**< TAMP_IN6 on PD4 (fixed)                                   */
    TAMP_IN7_PIN_PC1,           /**< TAMP_IN7 on PC1 (fixed)                                   */
    TAMP_IN8_PIN_PD10,          /**< TAMP_IN8 on PD10 (fixed)                                  */
#else
    TAMP_IN1_PIN_PC13 = 0u,     /**< RTC_TAMP1 on PC13 (fixed)                                 */
#if defined(TAMP_LINE_HAS_IN2_PI8)
    TAMP_IN2_PIN_PI8,           /**< RTC_TAMP2 on PI8 (fixed, lines with the port I pins)      */
#endif
    TAMP_IN3_PIN_PC1,           /**< RTC_TAMP3 on PC1 (fixed)                                  */
#endif /* TAMP_LINE_HAS_EXT_4_8 */
    TAMP_IN_PIN_UNUSED,         /**< No pin assigned to the tamper input                       */
    TAMP_IN_PIN_CNT             /**< Count of available tamper input pin items                */
}   tamp_InputPin_t;


/**
 * \brief Active tamper output pin table (same recipe as \ref tamp_InputPin_t; only STM32H7R /
 *        STM32H7S have TAMP_OUTx pins).
 */
typedef enum
{
#if defined(TAMP_LINE_HAS_EXT_4_8)
    TAMP_OUT1_PIN_PB9 = 0u,     /**< TAMP_OUT1 on PB9 (fixed)                                  */
    TAMP_OUT2_PIN_PC13,         /**< TAMP_OUT2 on PC13 (fixed)                                 */
    TAMP_OUT3_PIN_PD4,          /**< TAMP_OUT3 on PD4 (fixed)                                  */
    TAMP_OUT4_PIN_PD5,          /**< TAMP_OUT4 on PD5 (fixed)                                  */
    TAMP_OUT5_PIN_PE0,          /**< TAMP_OUT5 on PE0 (fixed)                                  */
    TAMP_OUT6_PIN_PE1,          /**< TAMP_OUT6 on PE1 (fixed)                                  */
    TAMP_OUT7_PIN_PD10,         /**< TAMP_OUT7 on PD10 (fixed)                                 */
    TAMP_OUT8_PIN_PC1,          /**< TAMP_OUT8 on PC1 (fixed)                                  */
    TAMP_OUT_PIN_UNUSED,        /**< No output pin assigned (passive tamper)                   */
#else
    TAMP_OUT_PIN_UNUSED = 0u,   /**< No output pin assigned (passive tamper)                   */
#endif /* TAMP_LINE_HAS_EXT_4_8 */
    TAMP_OUT_PIN_CNT            /**< Count of available tamper output pin items                */
}   tamp_OutputPin_t;


/**
 * \brief Internal tamper source identification (only the ones the device line has).
 *
 * RM0455 Table "TAMP interconnection" (STM32H7A3 / H7B0 / H7B3: ITAMP1 .. ITAMP6, ITAMP8, the
 * ITAMP6 source is the ST manufacturer readout) and RM0477 (STM32H7R / STM32H7S: as STM32H5,
 * ITAMP7 - the ADC2 watchdog - is not part of the interface). The older RTC has no internal
 * tamper: the list is empty there and the internal tamper functions return an error.
 */
typedef enum
{
#if defined(TAMP_LINE_HAS_INTERNAL)
    TAMP_INT_BACKUP_VOLTAGE = 0u, /**< ITAMP1: backup domain voltage monitoring       */
    TAMP_INT_TEMPERATURE,         /**< ITAMP2: temperature monitoring                 */
    TAMP_INT_LSE_FAIL,            /**< ITAMP3: LSE monitoring (LSECSS)                */
    TAMP_INT_HSE_FAIL,            /**< ITAMP4: HSE monitoring                         */
    TAMP_INT_RTC_CALENDAR_OVF,    /**< ITAMP5: RTC calendar overflow                  */
    TAMP_INT_DEBUG_ACCESS,        /**< ITAMP6: JTAG / SWD access (ST readout)         */
    TAMP_INT_MONOTONIC_OVF,       /**< ITAMP8: monotonic counter 1 overflow           */
#if defined(TAMP_LINE_HAS_EXT_4_8)
    TAMP_INT_CRYPTO_FAULT,        /**< ITAMP9: cryptographic peripherals fault        */
    TAMP_INT_IWDG_RESET,          /**< ITAMP11: IWDG reset while a tamper flag is set */
    TAMP_INT_SYSTEM_FAULT,        /**< ITAMP15: system fault                          */
#endif
    TAMP_INT_CNT                  /**< Count of available internal tamper sources     */
#else
    TAMP_INT_CNT = 0u             /**< No internal tamper source (older RTC)          */
#endif /* TAMP_LINE_HAS_INTERNAL */
}   tamp_InternalId_t;


/** \brief Common tamper identification (external + internal) used by the reaction and status API. */
typedef enum
{
    TAMP_ID_EXTERNAL = 0u, /**< The tamper id refers to \ref tamp_ExternalId_t */
    TAMP_ID_INTERNAL       /**< The tamper id refers to \ref tamp_InternalId_t */
}   tamp_IdKind_t;


/** \brief Index of a tamper input inside \ref tamp_ExternalId_t or \ref tamp_InternalId_t. */
typedef uint8_t tamp_TamperIndex_t;


/** \brief Number of external tamper pairs passed to \ref Tamp_Set_ActiveTamperPairs. */
typedef uint8_t tamp_PairCnt_t;


/** \brief Tamper id (kind + the index of \ref tamp_ExternalId_t or \ref tamp_InternalId_t). */
typedef struct
{
    tamp_IdKind_t      Kind;  /**< Selects which of the two indices below applies              */
    tamp_TamperIndex_t Index; /**< Index into \ref tamp_ExternalId_t or \ref tamp_InternalId_t */
}   tamp_TamperId_t;


/** \brief External tamper trigger condition. */
typedef enum
{
    TAMP_TRIGGER_RISING = 0u, /**< Edge detection, rising edge  */
    TAMP_TRIGGER_FALLING,     /**< Edge detection, falling edge */
    TAMP_TRIGGER_LOW_LEVEL,   /**< Level detection, low level   */
    TAMP_TRIGGER_HIGH_LEVEL   /**< Level detection, high level  */
}   tamp_Trigger_t;


/** \brief Digital filter sample count (TAMPFREQ-clocked debounce of the tamper input). */
typedef enum
{
    TAMP_FILTER_1_SAMPLE = 0u, /**< No filter, 1 sample is enough to trigger the event */
    TAMP_FILTER_2_SAMPLES,     /**< 2 consecutive samples required                     */
    TAMP_FILTER_4_SAMPLES,     /**< 4 consecutive samples required                     */
    TAMP_FILTER_8_SAMPLES      /**< 8 consecutive samples required                     */
}   tamp_FilterSamples_t;


/** \brief Digital filter sampling frequency, derived from tamp_ker_ck (RTCCLK, typ. LSE / 32768 Hz). */
typedef enum
{
    TAMP_FILTER_FREQ_DIV_32768 = 0u, /**< RTCCLK / 32768 */
    TAMP_FILTER_FREQ_DIV_16384,      /**< RTCCLK / 16384 */
    TAMP_FILTER_FREQ_DIV_8192,       /**< RTCCLK / 8192  */
    TAMP_FILTER_FREQ_DIV_4096,       /**< RTCCLK / 4096  */
    TAMP_FILTER_FREQ_DIV_2048,       /**< RTCCLK / 2048  */
    TAMP_FILTER_FREQ_DIV_1024,       /**< RTCCLK / 1024  */
    TAMP_FILTER_FREQ_DIV_512,        /**< RTCCLK / 512   */
    TAMP_FILTER_FREQ_DIV_256         /**< RTCCLK / 256   */
}   tamp_FilterFreq_t;


/** \brief Pull-up precharge duration applied to the input before it is sampled. */
typedef enum
{
    TAMP_PRECHARGE_1_CYCLE = 0u, /**< 1 RTCCLK cycle  */
    TAMP_PRECHARGE_2_CYCLES,     /**< 2 RTCCLK cycles */
    TAMP_PRECHARGE_4_CYCLES,     /**< 4 RTCCLK cycles */
    TAMP_PRECHARGE_8_CYCLES      /**< 8 RTCCLK cycles */
}   tamp_Precharge_t;


/** \brief Tamper reaction mode. */
typedef enum
{
    TAMP_MODE_DISABLED = 0u,  /**< Internal tamper not enabled; as a reaction it behaves as potential */
    TAMP_MODE_POTENTIAL,      /**< Flag and interrupt only, software decides                          */
    TAMP_MODE_CONFIRMED       /**< Hardware erase of the configured secrets at once                   */
}   tamp_Mode_t;


/** \brief Bit mask of the device secrets erased by a confirmed tamper (OR of these flags). */
typedef enum
{
    TAMP_ERASE_NONE        = 0x00u, /**< Nothing is erased (potential mode only)    */
    TAMP_ERASE_BACKUP_REGS = 0x01u, /**< TAMP backup registers are erased           */
    TAMP_ERASE_BACKUP_SRAM = 0x02u, /**< Backup SRAM is erased                      */
    TAMP_ERASE_SRAM2       = 0x04u, /**< SRAM2 content is erased                    */
    TAMP_ERASE_CACHES      = 0x08u, /**< ICACHE / DCACHE content is erased          */
    TAMP_ERASE_CRYPTO      = 0x10u  /**< SAES / AES / HASH / PKA secrets are erased */
}   tamp_EraseScope_t;


/** \brief Bit mask of external + internal tamper events (status read / clear). */
typedef uint32_t tamp_TamperMask_t;


/** \brief External tamper input configuration. */
typedef struct
{
    tamp_Trigger_t       Trigger;       /**< Edge / level condition that raises the event                      */
    tamp_FilterSamples_t FilterSamples; /**< Digital filter sample count                                       */
    tamp_FilterFreq_t    FilterFreq;    /**< Digital filter sampling frequency                                 */
    tamp_Precharge_t     Precharge;     /**< Pull-up precharge duration                                        */
    tamp_FunctionState_t Active;        /**< TAMP_FUNCTION_ACTIVE selects the active (mesh) mode, else passive */
    tamp_InputPin_t      InputPin;      /**< Input pin item, never \ref TAMP_IN_PIN_UNUSED                     */
    tamp_OutputPin_t     OutputPin;     /**< Output pin of the active mode, else \ref TAMP_OUT_PIN_UNUSED      */
}   tamp_ExternalConfig_t;


/** \brief Reaction configuration of one tamper (external or internal). */
typedef struct
{
    tamp_Mode_t          Mode;       /**< Confirmed or potential                        */
    tamp_EraseScope_t    EraseScope; /**< Secrets erased when the reaction is confirmed */
    tamp_FunctionState_t Timestamp;  /**< Whether the event is timestamped in the RTC   */
}   tamp_Reaction_t;


/** \brief Backup register index (0 .. \ref Tamp_Get_BackupRegisterCount - 1). */
typedef uint8_t tamp_BackupIndex_t;


/** \brief Backup register count type. */
typedef uint8_t tamp_BackupCnt_t;


/** \brief 32-bit data of a backup register. */
typedef uint32_t tamp_BackupData_t;


/** \brief Protected backup register areas (TrustZone zone boundaries of STM32H5; STM32H7 has no
 *  TAMP_SECCFGR: only zero areas are accepted, see \ref Tamp_Set_BackupAreas). */
typedef struct
{
    tamp_BackupIndex_t ReadWriteSecureCount; /**< Zone 1: BKPRWSEC, read/write secure only     */
    tamp_BackupIndex_t WriteSecureCount;     /**< Zone 2: BKPWSEC, read nonsecure/write secure */
}   tamp_BackupAreas_t;


/** \brief External / internal tamper event callback, called from the TAMP interrupt. */
typedef void ( tamp_TamperIsr_t )( tamp_TamperMask_t tamperMask );


/** \brief Full module configuration used by \ref Tamp_Init. */
typedef struct
{
    tamp_ExternalConfig_t External[ TAMP_EXT_CNT ];                /**< External tamper configuration table           */
#if defined(TAMP_LINE_HAS_INTERNAL)
    tamp_Mode_t           InternalMode[ TAMP_INT_CNT ];            /**< Mode of every internal tamper                 */
#endif
    tamp_Reaction_t       Reaction[ TAMP_EXT_CNT + TAMP_INT_CNT ]; /**< Reaction per id, external first               */
    tamp_BackupAreas_t    BackupAreas;                             /**< Backup register protected areas configuration */
    tamp_TamperIsr_t     *TamperCallback;                          /**< \ref TAMP_NULL_PTR disables the interrupt     */
    tamp_IrqPrio_t        IrqPriority;                             /**< TAMP interrupt priority (0 - highest)         */
}   tamp_Config_t;

/* ========================== EXPORTED VARIABLES ============================ */

/* ========================= EXPORTED FUNCTIONS ============================= */


#endif /* TAMP_TAMP_TYPES_H */
