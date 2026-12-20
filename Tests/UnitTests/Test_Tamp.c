/**
 * \author Mr.Nobody
 * \file Test_Tamp.c
 * \ingroup Tamp
 * \brief Unit tests of the Tamp module (STM32H7, STM32H7R / STM32H7S).
 *
 * Tamp.c and Tamp_Reg.c are compiled unchanged. The tamper registers are emulated by RegMem (plain
 * memory: write-1-to-clear, write-0-to-clear and the other hardware side effects are not emulated,
 * tests write and read back the exact bit pattern the code under test is expected to produce).
 * Gpio, Nvic, Pwr and Rcc are mocked by CMock.
 *
 * The registers are addressed by their role in the variant of the build: the tamper part of the
 * older RTC (STM32H72x / H73x / H742 .. H757: RTC_TAMPCR - RTC_TAFCR on STM32H72x / H73x - for the
 * enable, trigger, no-erase and interrupt bits, the flags in RTC_ISR, RTC_BKPxR), the TAMP of
 * STM32H7A3 / H7B0 / H7B3 and of STM32H7R / STM32H7S (TAMP_CR1 / CR2 / IER / SR / SCR, TAMP_CR3 only
 * on STM32H7R / STM32H7S, TAMP_BKPxR).
 */

/* ============================= INCLUDES =================================== */
#include "unity.h"                          /* Unity testing framework        */
#include "RegMem.h"                         /* Register memory emulation      */
#include "Tamp_Port.h"                       /* Module under test              */
#include "MockGpio_Port.h"                   /* GPIO module mock               */
#include "MockNvic_Port.h"                   /* NVIC module mock               */
#include "MockPwr_Port.h"                    /* PWR module mock                */
#include "MockRcc_Port.h"                    /* RCC module mock                */
#include "Stm32.h"                           /* TAMP registers definition      */
/* ============================= TYPEDEFS =================================== */

/* ======================= FORWARD DECLARATIONS ============================= */

static void UtTamp_Init_Default( void );
static void UtTamp_Init_Callback( void );
static void UtTamp_Expect_AnalogPin( gpio_PortId_t gpioPort, gpio_PinId_t gpioPin );
static void UtTamp_Fill_ExternalConfig( tamp_ExternalConfig_t * const tamperConfig,
                                        tamp_Trigger_t trigger,
                                        tamp_FilterSamples_t filterSamples );
static void UtTamp_Set_Flag( uint32_t flagMask );
static void UtTamp_TamperCallback( tamp_TamperMask_t tamperMask );

/* ========================== SYMBOLIC CONSTANTS ============================ */

/** Backup register index used by the tests (any valid index works) */
#define UT_TAMP_BACKUP_INDEX                ( 5u )

/** Out-of-range backup register index (one past the last valid one) */
#define UT_TAMP_BACKUP_INDEX_INVALID        ( 32u )

/** Backup register data pattern used by the tests */
#define UT_TAMP_BACKUP_DATA                 ( 0xA5A5A5A5u )

/** Hardware backup register count (TAMP_BKP0R .. TAMP_BKP31R, RTC_BKP0R .. RTC_BKP31R) */
#define UT_TAMP_BACKUP_REG_CNT               ( 32u )

/** Protected area size requested by the backup areas test (STM32H7 has no TrustZone) */
#define UT_TAMP_AREAS_ZONE_CNT               ( 4u )

/** Bits of the external tampers in the status mask of the module (TAMP_SR layout) */
#define UT_TAMP_STATUS_EXT_1                 ( 0x1u )
#define UT_TAMP_STATUS_EXT_2                 ( 0x2u )

/** Interrupt priority used by the tests */
#define UT_TAMP_IRQ_PRIO                     ( 6u )

/** Count of the calls of the callback */
#define UT_TAMP_CALLS_NONE                   ( 0u )
#define UT_TAMP_CALLS_ONCE                   ( 1u )

/** Registers and bits of the variant of the build */
#if defined(TAMP_LINE_RTC_TAMPER)
#define UT_TAMP_BKP5                         ( RTC->BKP5R )
#if defined(RTC_TAFCR_TAMP1E)
#define UT_TAMP_TAMPCR                       ( RTC->TAFCR )
#else
#define UT_TAMP_TAMPCR                       ( RTC->TAMPCR )
#endif
#define UT_TAMP_ENABLE_REG                   ( UT_TAMP_TAMPCR )
#define UT_TAMP_CONFIG_REG                   ( UT_TAMP_TAMPCR )
#define UT_TAMP_IRQ_REG                      ( UT_TAMP_TAMPCR )
#define UT_TAMP_EXT1_ENABLE                  ( RTC_TAMPCR_TAMP1E )
#define UT_TAMP_EXT3_ENABLE                  ( RTC_TAMPCR_TAMP3E )
#define UT_TAMP_EXT1_TRG                     ( RTC_TAMPCR_TAMP1TRG )
#define UT_TAMP_EXT1_NOERASE                 ( RTC_TAMPCR_TAMP1NOERASE )
#define UT_TAMP_EXT1_IE                      ( RTC_TAMPCR_TAMP1IE )
#define UT_TAMP_FLT_POS                      ( RTC_TAMPCR_TAMPFLT_Pos )
#define UT_TAMP_FLT_MSK                      ( RTC_TAMPCR_TAMPFLT )
#define UT_TAMP_IRQ                          ( NVIC_PERIPH_IRQ_TAMP_STAMP )
#else
#define UT_TAMP_BKP5                         ( TAMP->BKP5R )
#define UT_TAMP_ENABLE_REG                   ( TAMP->CR1 )
#define UT_TAMP_CONFIG_REG                   ( TAMP->CR2 )
#define UT_TAMP_IRQ_REG                      ( TAMP->IER )
#define UT_TAMP_EXT1_ENABLE                  ( TAMP_CR1_TAMP1E )
#define UT_TAMP_EXT3_ENABLE                  ( TAMP_CR1_TAMP3E )
#define UT_TAMP_EXT1_TRG                     ( TAMP_CR2_TAMP1TRG )
#if defined(TAMP_CR2_TAMP1POM)
#define UT_TAMP_EXT1_NOERASE                 ( TAMP_CR2_TAMP1POM )
#else
#define UT_TAMP_EXT1_NOERASE                 ( TAMP_CR2_TAMP1NOERASE )
#endif
#define UT_TAMP_EXT1_IE                      ( TAMP_IER_TAMP1IE )
#define UT_TAMP_FLT_POS                      ( TAMP_FLTCR_TAMPFLT_Pos )
#define UT_TAMP_FLT_MSK                      ( TAMP_FLTCR_TAMPFLT )
#if defined(STM32H7RS)
#define UT_TAMP_IRQ                          ( NVIC_PERIPH_IRQ_TAMP )
#else
#define UT_TAMP_IRQ                          ( NVIC_PERIPH_IRQ_RTC_TAMP_STAMP_CSS_LSE )
#endif
#endif /* TAMP_LINE_RTC_TAMPER */

/** Register holding the filter field (TAMP_FLTCR, the older RTC RTC_TAMPCR) */
#if defined(TAMP_LINE_RTC_TAMPER)
#define UT_TAMP_FILTER_REG                   ( UT_TAMP_TAMPCR )
#else
#define UT_TAMP_FILTER_REG                   ( TAMP->FLTCR )
#endif

#if defined(TAMP_LINE_HAS_INTERNAL)
/** TAMP_CR1 enable bit of the internal tamper 6 (debug access) */
#define UT_TAMP_ITAMP6_ENABLE                ( TAMP_CR1_ITAMP6E )
/** Enable bits of the internal tampers of the line in TAMP_CR1 (ITAMP1 .. 6, 8; STM32H7R / STM32H7S + 9, 11, 15) */
#if defined(TAMP_LINE_HAS_EXT_4_8)
#define UT_TAMP_ITAMP_BITS_ALL               ( 0x45BFu )
#else
#define UT_TAMP_ITAMP_BITS_ALL               ( 0x00BFu )
#endif
#endif /* TAMP_LINE_HAS_INTERNAL */

#if defined(TAMP_LINE_HAS_EXT_4_8)
/** TAMP_CR3 potential mode bit of the internal tamper 6 (debug access) and 15 (system fault) */
#define UT_TAMP_ITAMP6_POM                   ( 0x20u )
#define UT_TAMP_ITAMP15_POM                  ( 0x4000u )
#endif

/* ========================== LOCAL VARIABLES =============================== */

/** Expected Gpio_Init configuration of the analog tamper pin (kept until the mock is verified) */
static gpio_Config_t utTamp_ExpectedGpio;

/** Last mask passed to the callback and the count of its calls */
static tamp_TamperMask_t utTamp_CbMask;
static uint32_t          utTamp_CbCnt;

/* ============================ TEST FIXTURE ================================ */

void setUp( void )
{
    TEST_ASSERT_EQUAL( REGMEM_REQUEST_OK, RegMem_Reset() );

    utTamp_CbMask = (tamp_TamperMask_t)0u;
    utTamp_CbCnt  = UT_TAMP_CALLS_NONE;
}


void tearDown( void )
{
    /* Mocks are verified by generated runner */
}

/* ========================== MODULE VERSION ================================ */

/**
 * \brief The module version is returned with the fields populated.
 * \par Expected results
 * Major / minor / patch fields hold the compiled-in version.
 */
void Ut_Tamp_Get_ModuleVersion_Call_ReturnsVersion( void )
{
    const tamp_ModuleVersion_t version = Tamp_Get_ModuleVersion();

    TEST_ASSERT_EQUAL( 1u, version.Major );
    TEST_ASSERT_EQUAL( 0u, version.Minor );
    TEST_ASSERT_EQUAL( 0u, version.Patch );
}

/* ========================== DEFAULT CONFIG ================================ */

/**
 * \brief A null configuration pointer is rejected.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned.
 */
void Ut_Tamp_Get_DefaultConfig_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Get_DefaultConfig( TAMP_NULL_PTR ) );
}


/**
 * \brief The default configuration is safe: everything inactive, no pin, potential reaction.
 * \par Expected results
 * No input / output pin, passive, potential reaction without erase, internal tampers disabled
 * (lines with internal tampers), no protected backup area, no callback.
 */
void Ut_Tamp_Get_DefaultConfig_ValidPtr_FillsDefaults( void )
{
    tamp_Config_t tampConfig;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_DefaultConfig( &tampConfig ) );
    TEST_ASSERT_EQUAL( TAMP_IN_PIN_UNUSED, tampConfig.External[ TAMP_EXT_1 ].InputPin );
    TEST_ASSERT_EQUAL( TAMP_OUT_PIN_UNUSED, tampConfig.External[ TAMP_EXT_1 ].OutputPin );
    TEST_ASSERT_EQUAL( TAMP_FUNCTION_INACTIVE, tampConfig.External[ TAMP_EXT_1 ].Active );
    TEST_ASSERT_EQUAL( TAMP_MODE_POTENTIAL, tampConfig.Reaction[ TAMP_EXT_1 ].Mode );
    TEST_ASSERT_EQUAL( TAMP_ERASE_NONE, tampConfig.Reaction[ TAMP_EXT_1 ].EraseScope );
#if defined(TAMP_LINE_HAS_INTERNAL)
    TEST_ASSERT_EQUAL( TAMP_MODE_DISABLED, tampConfig.InternalMode[ TAMP_INT_DEBUG_ACCESS ] );
#endif
    TEST_ASSERT_EQUAL( 0u, tampConfig.BackupAreas.ReadWriteSecureCount );
    TEST_ASSERT_EQUAL( 0u, tampConfig.BackupAreas.WriteSecureCount );
    TEST_ASSERT_EQUAL( TAMP_NULL_PTR, tampConfig.TamperCallback );
}

/* ========================== BACKUP REGISTERS ============================== */

/**
 * \brief A valid backup register index is written and the value is read back.
 * \par Expected results
 * \ref Tamp_Set_BackupRegister takes the interface clock and the backup domain access for the write
 * and writes the backup register directly (RTC_BKP5R / TAMP_BKP5R), \ref Tamp_Get_BackupRegister
 * reads the same value back.
 */
void Ut_Tamp_Set_BackupRegister_ValidIndex_WritesRegister( void )
{
    tamp_BackupData_t readBack = 0u;

    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );
    Pwr_Set_BackupAccessActive_ExpectAndReturn( PWR_REQUEST_OK );
    Pwr_Set_BackupAccessInactive_ExpectAndReturn( PWR_REQUEST_OK );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_BackupRegister( UT_TAMP_BACKUP_INDEX, UT_TAMP_BACKUP_DATA ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_BACKUP_DATA, UT_TAMP_BKP5 );

    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_BackupRegister( UT_TAMP_BACKUP_INDEX, &readBack ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_BACKUP_DATA, readBack );
}


/**
 * \brief An out-of-range backup register index is rejected.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned, nothing is written.
 */
void Ut_Tamp_Set_BackupRegister_OutOfRangeIndex_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR,
                       Tamp_Set_BackupRegister( UT_TAMP_BACKUP_INDEX_INVALID, UT_TAMP_BACKUP_DATA ) );
}


/**
 * \brief Reading a backup register through a null output pointer is rejected.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned.
 */
void Ut_Tamp_Get_BackupRegister_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Get_BackupRegister( UT_TAMP_BACKUP_INDEX, TAMP_NULL_PTR ) );
}


/**
 * \brief The backup register count matches the hardware (32 registers).
 * \par Expected results
 * \ref Tamp_Get_BackupRegisterCount returns 32.
 */
void Ut_Tamp_Get_BackupRegisterCount_Call_Returns32( void )
{
    tamp_BackupCnt_t registerCnt = 0u;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_BackupRegisterCount( &registerCnt ) );
    TEST_ASSERT_EQUAL( UT_TAMP_BACKUP_REG_CNT, registerCnt );
}


/**
 * \brief STM32H7 has no TrustZone: only the configuration without protected areas is accepted.
 * \par Expected results
 * Zero areas return \ref TAMP_REQUEST_OK without a register access, a protected zone and a null pointer
 * return \ref TAMP_REQUEST_ERROR.
 */
void Ut_Tamp_Set_BackupAreas_NoTrustZone_AcceptsOnlyZeroAreas( void )
{
    tamp_BackupAreas_t areas = { 0u };

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_BackupAreas( &areas ) );

    areas.WriteSecureCount = UT_TAMP_AREAS_ZONE_CNT;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_BackupAreas( &areas ) );

    areas.WriteSecureCount     = 0u;
    areas.ReadWriteSecureCount = UT_TAMP_AREAS_ZONE_CNT;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_BackupAreas( &areas ) );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_BackupAreas( TAMP_NULL_PTR ) );
}

/* ========================== STATUS ======================================== */

/**
 * \brief A pending tamper flag is reported in the layout of TAMP_SR.
 * \par Expected results
 * TAMP1F set (RTC_ISR.TAMP1F on the older RTC): the status mask holds bit 0.
 */
void Ut_Tamp_Get_TamperStatus_PresetFlag_ReturnsFlag( void )
{
    tamp_TamperMask_t tamperStatus = (tamp_TamperMask_t)0u;

#if defined(TAMP_LINE_RTC_TAMPER)
    UtTamp_Set_Flag( RTC_ISR_TAMP1F );
#else
    UtTamp_Set_Flag( TAMP_SR_TAMP1F );
#endif
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_TamperStatus( &tamperStatus ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_STATUS_EXT_1, tamperStatus );
}


/**
 * \brief A null status pointer is rejected.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned.
 */
void Ut_Tamp_Get_TamperStatus_NullPtr_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Get_TamperStatus( TAMP_NULL_PTR ) );
}


/**
 * \brief Clearing a tamper flag writes only its clear bit.
 * \par Expected results
 * TAMP_SCR holds CTAMP2F. The older RTC: RTC_ISR.TAMP2F is written 0, the other tamper and RTC event
 * flags are written 1 (no read-modify-write that could clear them), INIT keeps its state (cleared).
 */
void Ut_Tamp_Set_TamperStatusClear_Flag_WritesClearBit( void )
{
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );
    Pwr_Set_BackupAccessActive_ExpectAndReturn( PWR_REQUEST_OK );
    Pwr_Set_BackupAccessInactive_ExpectAndReturn( PWR_REQUEST_OK );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_TamperStatusClear( UT_TAMP_STATUS_EXT_2 ) );
#if defined(TAMP_LINE_RTC_TAMPER)
    TEST_ASSERT_BITS_LOW( ( RTC_ISR_TAMP2F | RTC_ISR_INIT ), RTC->ISR );
    TEST_ASSERT_BITS_HIGH( ( RTC_ISR_TAMP1F | RTC_ISR_TAMP3F | RTC_ISR_ALRAF | RTC_ISR_WUTF ), RTC->ISR );
#else
    TEST_ASSERT_EQUAL_HEX32( TAMP_SCR_CTAMP2F, TAMP->SCR );
#endif
}

/* ========================== INIT / DEINIT ================================= */

/**
 * \brief The Init enables the backup domain write access through the Pwr module.
 * \par Expected results
 * \ref Pwr_Set_BackupAccessActive is called once (the mock verifies it), \ref TAMP_REQUEST_OK, the
 * interrupt enable of TAMP1 stays cleared (no callback).
 */
void Ut_Tamp_Init_DefaultConfig_CallsPwrBackupAccessActive( void )
{
    UtTamp_Init_Default();

    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_IE, UT_TAMP_IRQ_REG );
}


/**
 * \brief The Init with a callback sets the interrupt priority and the interrupt enable of TAMP1.
 * \par Expected results
 * The Nvic mock gets the priority of the tamper line of the variant, the interrupt enable reads back
 * as written.
 */
void Ut_Tamp_Init_Callback_SetsPriorityAndInterruptEnable( void )
{
    UtTamp_Init_Callback();

    TEST_ASSERT_BITS_HIGH( UT_TAMP_EXT1_IE, UT_TAMP_IRQ_REG );
}


/**
 * \brief The Pwr module refuses the backup domain write access.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned, the module is deinitialized (a setter that needs the initialized
 * module is rejected), no access is released (none was granted).
 */
void Ut_Tamp_Init_PwrBackupAccessFails_ReturnsErrorAndDeinitializes( void )
{
    tamp_Config_t tampConfig;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_DefaultConfig( &tampConfig ) );
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );
    Pwr_Set_BackupAccessActive_ExpectAndReturn( PWR_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Init( &tampConfig ) );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_TamperActive( TAMP_EXT_1 ) );
    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_ENABLE, UT_TAMP_ENABLE_REG );
}


/**
 * \brief The Rcc module refuses the interface clock: the Init fails before the Pwr module is called.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned, no Pwr call, the module stays deinitialized.
 */
void Ut_Tamp_Init_RccInterfaceClockFails_ReturnsErrorNoPwrCall( void )
{
    tamp_Config_t tampConfig;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_DefaultConfig( &tampConfig ) );
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Init( &tampConfig ) );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_TamperActive( TAMP_EXT_1 ) );
}


/**
 * \brief A second Init of an initialized module does not take a second Pwr reference; the Deinit
 *        releases the access once.
 * \par Expected results
 * \ref Pwr_Set_BackupAccessActive once, \ref Pwr_Set_BackupAccessInactive once.
 */
void Ut_Tamp_Init_CalledTwice_TakesOnePwrReference( void )
{
    tamp_Config_t tampConfig;

    UtTamp_Init_Default();
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_DefaultConfig( &tampConfig ) );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Init( &tampConfig ) );

    Pwr_Set_BackupAccessInactive_ExpectAndReturn( PWR_REQUEST_OK );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Deinit() );
}


/**
 * \brief The Deinit releases the backup domain write access and disables the tampers.
 * \par Expected results
 * \ref Pwr_Set_BackupAccessInactive once, \ref TAMP_REQUEST_OK, the enable bit of TAMP1 is cleared; a
 * second Deinit releases nothing.
 */
void Ut_Tamp_Deinit_AfterInit_ReleasesPwrBackupAccess( void )
{
    UtTamp_Init_Default();
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_TamperActive( TAMP_EXT_1 ) );

    Pwr_Set_BackupAccessInactive_ExpectAndReturn( PWR_REQUEST_OK );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Deinit() );
    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_ENABLE, UT_TAMP_ENABLE_REG );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Deinit() );
}


/**
 * \brief The Pwr module refuses the release of the access.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned, the module is deinitialized anyway.
 */
void Ut_Tamp_Deinit_PwrReleaseFails_ReturnsError( void )
{
    UtTamp_Init_Default();
    Pwr_Set_BackupAccessInactive_ExpectAndReturn( PWR_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Deinit() );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_TamperActive( TAMP_EXT_1 ) );
}

/* ========================== BACKUP ACCESS ================================= */

/**
 * \brief The Pwr module refuses the access for a backup register write.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned and the register is not written.
 */
void Ut_Tamp_Set_BackupRegister_PwrAccessFails_ReturnsErrorNoWrite( void )
{
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );
    Pwr_Set_BackupAccessActive_ExpectAndReturn( PWR_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_BackupRegister( UT_TAMP_BACKUP_INDEX, UT_TAMP_BACKUP_DATA ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, UT_TAMP_BKP5 );
}


/**
 * \brief An initialized module already holds the access: a backup register write calls no Pwr function.
 * \par Expected results
 * \ref TAMP_REQUEST_OK, the register holds the value, the mock sees no further call.
 */
void Ut_Tamp_Set_BackupRegister_Initialized_NoPwrCall( void )
{
    UtTamp_Init_Default();

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_BackupRegister( UT_TAMP_BACKUP_INDEX, UT_TAMP_BACKUP_DATA ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_BACKUP_DATA, UT_TAMP_BKP5 );
}


/**
 * \brief The Rcc module refuses the interface clock for a backup register write.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned, no Pwr call, the register is not written.
 */
void Ut_Tamp_Set_BackupRegister_RccInterfaceClockFails_ReturnsErrorNoWrite( void )
{
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_BackupRegister( UT_TAMP_BACKUP_INDEX, UT_TAMP_BACKUP_DATA ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, UT_TAMP_BKP5 );
}


/**
 * \brief A backup register is read without an initialized module: the interface clock is requested.
 * \par Expected results
 * \ref Rcc_Set_PeriphActive is called once with \c RCC_PERIPH_RTC_APB, the preset value is returned.
 */
void Ut_Tamp_Get_BackupRegister_Uninitialized_RequestsInterfaceClock( void )
{
    tamp_BackupData_t readBack = 0u;

    UT_TAMP_BKP5 = UT_TAMP_BACKUP_DATA;
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_BackupRegister( UT_TAMP_BACKUP_INDEX, &readBack ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_BACKUP_DATA, readBack );
}


/**
 * \brief An initialized module reads a backup register without a further Rcc call.
 * \par Expected results
 * The preset value is returned, the Rcc mock sees no call after the Init.
 */
void Ut_Tamp_Get_BackupRegister_Initialized_NoRccCall( void )
{
    tamp_BackupData_t readBack = 0u;

    UtTamp_Init_Default();
    UT_TAMP_BKP5 = UT_TAMP_BACKUP_DATA;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_BackupRegister( UT_TAMP_BACKUP_INDEX, &readBack ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_BACKUP_DATA, readBack );
}


/**
 * \brief The Rcc module refuses the interface clock for a backup register read.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned, the output keeps its value.
 */
void Ut_Tamp_Get_BackupRegister_RccInterfaceClockFails_ReturnsErrorNoRead( void )
{
    tamp_BackupData_t readBack = UT_TAMP_BACKUP_DATA;

    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Get_BackupRegister( UT_TAMP_BACKUP_INDEX, &readBack ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_BACKUP_DATA, readBack );
}


/**
 * \brief The Rcc module refuses the interface clock for a status read.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned, the output keeps its value.
 */
void Ut_Tamp_Get_TamperStatus_RccInterfaceClockFails_ReturnsErrorNoRead( void )
{
    tamp_TamperMask_t tamperStatus = (tamp_TamperMask_t)0u;

    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Get_TamperStatus( &tamperStatus ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, tamperStatus );
}

/* ========================== EXTERNAL TAMPERS ============================== */

/**
 * \brief After \ref Tamp_Set_ConfigLock, a new external tamper configuration is rejected.
 * \par Expected results
 * The first call (before the lock) succeeds, the second call (after the lock) is rejected with
 * \ref TAMP_REQUEST_ERROR.
 */
void Ut_Tamp_Set_ExternalTamper_AfterConfigLock_ReturnsError( void )
{
    tamp_ExternalConfig_t tamperConfig;

    UtTamp_Init_Default();
    UtTamp_Fill_ExternalConfig( &tamperConfig, TAMP_TRIGGER_FALLING, TAMP_FILTER_1_SAMPLE );
    UtTamp_Expect_AnalogPin( GPIO_PORT_C, GPIO_PIN_ID_13 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_ExternalTamper( TAMP_EXT_1, &tamperConfig ) );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_ConfigLock() );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_ExternalTamper( TAMP_EXT_1, &tamperConfig ) );
}


/**
 * \brief The rising edge trigger clears TAMP1TRG.
 * \par Expected results
 * \ref TAMP_REQUEST_OK, TAMP1TRG cleared, the filter field holds 0 (one sample).
 */
void Ut_Tamp_Set_ExternalTamper_TriggerRising_SetsTrgBitZero( void )
{
    tamp_ExternalConfig_t tamperConfig;

    UtTamp_Init_Default();
    UtTamp_Fill_ExternalConfig( &tamperConfig, TAMP_TRIGGER_RISING, TAMP_FILTER_1_SAMPLE );
    UT_TAMP_CONFIG_REG = UT_TAMP_EXT1_TRG;
    UtTamp_Expect_AnalogPin( GPIO_PORT_C, GPIO_PIN_ID_13 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_ExternalTamper( TAMP_EXT_1, &tamperConfig ) );
    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_TRG, UT_TAMP_CONFIG_REG );
    TEST_ASSERT_BITS_LOW( UT_TAMP_FLT_MSK, UT_TAMP_FILTER_REG );
}


/**
 * \brief The falling edge trigger sets TAMP1TRG.
 * \par Expected results
 * \ref TAMP_REQUEST_OK, TAMP1TRG set.
 */
void Ut_Tamp_Set_ExternalTamper_TriggerFalling_SetsTrgBitOne( void )
{
    tamp_ExternalConfig_t tamperConfig;

    UtTamp_Init_Default();
    UtTamp_Fill_ExternalConfig( &tamperConfig, TAMP_TRIGGER_FALLING, TAMP_FILTER_1_SAMPLE );
    UtTamp_Expect_AnalogPin( GPIO_PORT_C, GPIO_PIN_ID_13 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_ExternalTamper( TAMP_EXT_1, &tamperConfig ) );
    TEST_ASSERT_BITS_HIGH( UT_TAMP_EXT1_TRG, UT_TAMP_CONFIG_REG );
}


/**
 * \brief The low level trigger (with a filter) clears TAMP1TRG and writes the filter field.
 * \par Expected results
 * \ref TAMP_REQUEST_OK, TAMP1TRG cleared, the filter field holds the code of 4 samples (2).
 */
void Ut_Tamp_Set_ExternalTamper_TriggerLowLevel_SetsTrgBitZero( void )
{
    tamp_ExternalConfig_t tamperConfig;

    UtTamp_Init_Default();
    UtTamp_Fill_ExternalConfig( &tamperConfig, TAMP_TRIGGER_LOW_LEVEL, TAMP_FILTER_4_SAMPLES );
    UtTamp_Expect_AnalogPin( GPIO_PORT_C, GPIO_PIN_ID_13 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_ExternalTamper( TAMP_EXT_1, &tamperConfig ) );
    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_TRG, UT_TAMP_CONFIG_REG );
    TEST_ASSERT_EQUAL_HEX32( ( (uint32_t)TAMP_FILTER_4_SAMPLES << UT_TAMP_FLT_POS ),
                             ( UT_TAMP_FILTER_REG & UT_TAMP_FLT_MSK ) );
}


/**
 * \brief The high level trigger (with a filter) sets TAMP1TRG.
 * \par Expected results
 * \ref TAMP_REQUEST_OK, TAMP1TRG set.
 */
void Ut_Tamp_Set_ExternalTamper_TriggerHighLevel_SetsTrgBitOne( void )
{
    tamp_ExternalConfig_t tamperConfig;

    UtTamp_Init_Default();
    UtTamp_Fill_ExternalConfig( &tamperConfig, TAMP_TRIGGER_HIGH_LEVEL, TAMP_FILTER_2_SAMPLES );
    UtTamp_Expect_AnalogPin( GPIO_PORT_C, GPIO_PIN_ID_13 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_ExternalTamper( TAMP_EXT_1, &tamperConfig ) );
    TEST_ASSERT_BITS_HIGH( UT_TAMP_EXT1_TRG, UT_TAMP_CONFIG_REG );
}


/**
 * \brief A level trigger without a filter is rejected before any register is written.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR, no Gpio call, the trigger bit is not written.
 */
void Ut_Tamp_Set_ExternalTamper_LevelTriggerNoFilter_ReturnsError( void )
{
    tamp_ExternalConfig_t tamperConfig;

    UtTamp_Init_Default();
    UtTamp_Fill_ExternalConfig( &tamperConfig, TAMP_TRIGGER_HIGH_LEVEL, TAMP_FILTER_1_SAMPLE );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_ExternalTamper( TAMP_EXT_1, &tamperConfig ) );
    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_TRG, UT_TAMP_CONFIG_REG );
}


/**
 * \brief The activation and deactivation write the enable bit of the tamper.
 * \par Expected results
 * TAMP1E set after \ref Tamp_Set_TamperActive, cleared after \ref Tamp_Set_TamperInactive; the TAMP3
 * enable bit of the variant (RTC_TAMPCR bit 5 on the older RTC) is set for TAMP_EXT_3.
 */
void Ut_Tamp_Set_TamperActive_Inactive_WritesEnableBits( void )
{
    UtTamp_Init_Default();

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_TamperActive( TAMP_EXT_1 ) );
    TEST_ASSERT_BITS_HIGH( UT_TAMP_EXT1_ENABLE, UT_TAMP_ENABLE_REG );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_TamperInactive( TAMP_EXT_1 ) );
    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_ENABLE, UT_TAMP_ENABLE_REG );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_TamperActive( TAMP_EXT_3 ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_EXT3_ENABLE,
                             ( UT_TAMP_ENABLE_REG & ( UT_TAMP_EXT1_ENABLE | UT_TAMP_EXT3_ENABLE ) ) );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_TamperActive( TAMP_EXT_CNT ) );
}


/**
 * \brief The reaction of an external tamper writes its no-erase bit.
 * \par Expected results
 * Confirmed clears TAMP1NOERASE (TAMP1POM on STM32H7R / STM32H7S), potential sets it.
 */
void Ut_Tamp_Set_Reaction_External_WritesNoEraseBit( void )
{
    tamp_TamperId_t tamperId = { .Kind = TAMP_ID_EXTERNAL, .Index = (tamp_TamperIndex_t)TAMP_EXT_1 };
    tamp_Reaction_t reaction = { .Mode = TAMP_MODE_POTENTIAL, .EraseScope = TAMP_ERASE_NONE,
                                 .Timestamp = TAMP_FUNCTION_INACTIVE };

    UtTamp_Init_Default();

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_Reaction( tamperId, &reaction ) );
    TEST_ASSERT_BITS_HIGH( UT_TAMP_EXT1_NOERASE, UT_TAMP_CONFIG_REG );

    reaction.Mode = TAMP_MODE_CONFIRMED;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_Reaction( tamperId, &reaction ) );
    TEST_ASSERT_BITS_LOW( UT_TAMP_EXT1_NOERASE, UT_TAMP_CONFIG_REG );
}

/* ========================== INTERNAL TAMPERS ============================== */

/**
 * \brief The default configuration keeps the internal tampers disabled.
 * \par Expected results
 * Lines with internal tampers: the enable bits of the internal tampers preset in TAMP_CR1 are cleared
 * by \ref Tamp_Init. The older RTC has no internal tamper: \ref Tamp_Set_InternalTamper returns an error.
 */
void Ut_Tamp_Init_DefaultConfig_InternalTampersDisabled( void )
{
#if defined(TAMP_LINE_HAS_INTERNAL)
    TAMP->CR1 = ( UT_TAMP_ITAMP_BITS_ALL << TAMP_CR1_ITAMP1E_Pos );

    UtTamp_Init_Default();

    TEST_ASSERT_EQUAL_HEX32( 0u, ( TAMP->CR1 & ( UT_TAMP_ITAMP_BITS_ALL << TAMP_CR1_ITAMP1E_Pos ) ) );
#else
    UtTamp_Init_Default();

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_InternalTamper( (tamp_InternalId_t)0u, TAMP_MODE_CONFIRMED ) );
#endif
}


/**
 * \brief The modes of an internal tamper select its enable and potential mode bits.
 * \par Expected results
 * STM32H7R / STM32H7S: potential sets TAMP_CR3.ITAMP6POM and ITAMP6E, confirmed clears ITAMP6POM, disabled
 * clears ITAMP6E. STM32H7A3 / H7B0 / H7B3 (no TAMP_CR3): potential is rejected without a write, confirmed
 * sets ITAMP6E, disabled clears it. The older RTC: the test is ignored (no internal tamper).
 */
void Ut_Tamp_Set_InternalTamper_Modes_SelectEnableBits( void )
{
#if defined(TAMP_LINE_HAS_INTERNAL)
    UtTamp_Init_Default();

#if defined(TAMP_LINE_HAS_EXT_4_8)
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_InternalTamper( TAMP_INT_DEBUG_ACCESS, TAMP_MODE_POTENTIAL ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_ITAMP6_POM, TAMP->CR3 );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_ITAMP6_ENABLE, TAMP->CR1 );
#else
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_InternalTamper( TAMP_INT_DEBUG_ACCESS, TAMP_MODE_POTENTIAL ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, TAMP->CR1 );
#endif

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_InternalTamper( TAMP_INT_DEBUG_ACCESS, TAMP_MODE_CONFIRMED ) );
#if defined(TAMP_LINE_HAS_EXT_4_8)
    TEST_ASSERT_EQUAL_HEX32( 0u, TAMP->CR3 );
#endif
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_ITAMP6_ENABLE, TAMP->CR1 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_InternalTamper( TAMP_INT_DEBUG_ACCESS, TAMP_MODE_DISABLED ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, TAMP->CR1 );
#else
    TEST_IGNORE_MESSAGE( "Older RTC without internal tampers" );
#endif
}


/**
 * \brief The reaction of an internal tamper.
 * \par Expected results
 * STM32H7R / STM32H7S: the system fault (ITAMP15) potential sets ITAMP15POM, confirmed clears it.
 * STM32H7A3 / H7B0 / H7B3: confirmed is accepted, potential is rejected. The older RTC: an internal id
 * is rejected.
 */
void Ut_Tamp_Set_Reaction_Internal_FollowsVariant( void )
{
    tamp_TamperId_t tamperId = { .Kind = TAMP_ID_INTERNAL, .Index = 0u };
    tamp_Reaction_t reaction = { .Mode = TAMP_MODE_POTENTIAL, .EraseScope = TAMP_ERASE_NONE,
                                 .Timestamp = TAMP_FUNCTION_INACTIVE };

    UtTamp_Init_Default();

#if defined(TAMP_LINE_HAS_EXT_4_8)
    tamperId.Index = (tamp_TamperIndex_t)TAMP_INT_SYSTEM_FAULT;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_Reaction( tamperId, &reaction ) );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_ITAMP15_POM, TAMP->CR3 );

    reaction.Mode = TAMP_MODE_CONFIRMED;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_Reaction( tamperId, &reaction ) );
    TEST_ASSERT_EQUAL_HEX32( 0u, TAMP->CR3 );
#elif defined(TAMP_LINE_HAS_INTERNAL)
    tamperId.Index = (tamp_TamperIndex_t)TAMP_INT_DEBUG_ACCESS;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_Reaction( tamperId, &reaction ) );

    reaction.Mode = TAMP_MODE_CONFIRMED;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_Reaction( tamperId, &reaction ) );
#else
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_Reaction( tamperId, &reaction ) );
#endif
}

/* ========================== PIN GPIO INITIALIZATION ======================= */

/**
 * \brief A fixed input pin configures the GPIO in analog mode, no pull.
 * \par Expected results
 * \ref Gpio_Init is called for PC13 (TAMP_IN1 / RTC_TAMP1), \ref TAMP_REQUEST_OK is returned.
 */
void Ut_Tamp_InitInputGpio_FixedPin_ConfiguresGpio( void )
{
    UtTamp_Expect_AnalogPin( GPIO_PORT_C, GPIO_PIN_ID_13 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_InitInputGpio( TAMP_IN1_PIN_PC13 ) );
}


/**
 * \brief The unused pin items are rejected.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR for the unused input and output items, no Gpio call.
 */
void Ut_Tamp_InitGpio_UnusedPin_ReturnsError( void )
{
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_InitInputGpio( TAMP_IN_PIN_UNUSED ) );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_InitOutputGpio( TAMP_OUT_PIN_UNUSED ) );
}


/**
 * \brief A fixed output pin (STM32H7R / STM32H7S TAMP_OUT1 on PB9) configures the GPIO in analog mode.
 * \par Expected results
 * STM32H7R / STM32H7S: \ref Gpio_Init is called for PB9, \ref TAMP_REQUEST_OK. The other lines have no
 * TAMP_OUTx pin, the test is ignored there.
 */
void Ut_Tamp_InitOutputGpio_FixedPin_ConfiguresGpio( void )
{
#if defined(TAMP_LINE_HAS_EXT_4_8)
    UtTamp_Expect_AnalogPin( GPIO_PORT_B, GPIO_PIN_ID_9 );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_InitOutputGpio( TAMP_OUT1_PIN_PB9 ) );
#else
    TEST_IGNORE_MESSAGE( "Device line without TAMP_OUTx pins" );
#endif
}


/**
 * \brief A pin that the Gpio module refuses is reported.
 * \par Expected results
 * \ref TAMP_REQUEST_ERROR is returned for the input pin PC13.
 */
void Ut_Tamp_InitGpio_GpioInitFails_ReturnsError( void )
{
    Gpio_Init_ExpectAnyArgsAndReturn( GPIO_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_InitInputGpio( TAMP_IN1_PIN_PC13 ) );
}

/* ========================== INTERRUPT AND TASK ============================ */

/**
 * \brief The interrupt priority is passed to the Nvic module on the tamper line of the variant.
 * \par Expected results
 * \ref Tamp_Set_IrqPriority calls the Nvic mock for the line (TAMP_STAMP / RTC_TAMP_STAMP_CSS_LSE / TAMP)
 * and returns its result, an uninitialized module is rejected.
 */
void Ut_Tamp_Set_IrqPriority_Nvic_PassesLineAndPriority( void )
{
    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_IrqPriority( UT_TAMP_IRQ_PRIO ) );

    UtTamp_Init_Default();

    Nvic_Set_PeriphIrq_Prio_ExpectAndReturn( UT_TAMP_IRQ, UT_TAMP_IRQ_PRIO, NVIC_REQUEST_OK );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Set_IrqPriority( UT_TAMP_IRQ_PRIO ) );

    Nvic_Set_PeriphIrq_Prio_ExpectAndReturn( UT_TAMP_IRQ, UT_TAMP_IRQ_PRIO, NVIC_REQUEST_ERROR );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_ERROR, Tamp_Set_IrqPriority( UT_TAMP_IRQ_PRIO ) );
}


/**
 * \brief The polled task reports a tamper event to the callback and clears it.
 * \par Expected results
 * With TAMP1F pending \ref Tamp_Task calls the callback once with bit 0 and writes the clear of TAMP1
 * (TAMP_SCR.CTAMP1F; the older RTC: RTC_ISR.TAMP1F written 0, the other flags written 1).
 */
void Ut_Tamp_Task_PendingFlag_CallsCallbackAndClears( void )
{
    UtTamp_Init_Callback();

#if defined(TAMP_LINE_RTC_TAMPER)
    UtTamp_Set_Flag( RTC_ISR_TAMP1F );
#else
    UtTamp_Set_Flag( TAMP_SR_TAMP1F );
#endif

    Tamp_Task();

    TEST_ASSERT_EQUAL_UINT32( UT_TAMP_CALLS_ONCE, utTamp_CbCnt );
    TEST_ASSERT_EQUAL_HEX32( UT_TAMP_STATUS_EXT_1, utTamp_CbMask );
#if defined(TAMP_LINE_RTC_TAMPER)
    TEST_ASSERT_BITS_LOW( RTC_ISR_TAMP1F, RTC->ISR );
    TEST_ASSERT_BITS_HIGH( ( RTC_ISR_TAMP2F | RTC_ISR_TAMP3F ), RTC->ISR );
#else
    TEST_ASSERT_EQUAL_HEX32( TAMP_SCR_CTAMP1F, TAMP->SCR );
#endif
}

/* =========================== LOCAL FUNCTIONS ============================== */

/** Initializes the module with the all-inactive default configuration (no GPIO calls). */
static void UtTamp_Init_Default( void )
{
    tamp_Config_t tampConfig;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_DefaultConfig( &tampConfig ) );
    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );
    Pwr_Set_BackupAccessActive_ExpectAndReturn( PWR_REQUEST_OK );
    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Init( &tampConfig ) );
}


/** Initializes the module with the default configuration, the callback of the tests and its priority. */
static void UtTamp_Init_Callback( void )
{
    tamp_Config_t tampConfig;

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Get_DefaultConfig( &tampConfig ) );

    tampConfig.TamperCallback = UtTamp_TamperCallback;
    tampConfig.IrqPriority    = UT_TAMP_IRQ_PRIO;

    Rcc_Set_PeriphActive_ExpectAndReturn( RCC_PERIPH_RTC_APB, RCC_REQUEST_OK );
    Pwr_Set_BackupAccessActive_ExpectAndReturn( PWR_REQUEST_OK );
    Nvic_Set_PeriphIrq_Prio_ExpectAndReturn( UT_TAMP_IRQ, UT_TAMP_IRQ_PRIO, NVIC_REQUEST_OK );

    TEST_ASSERT_EQUAL( TAMP_REQUEST_OK, Tamp_Init( &tampConfig ) );
}


/**
 * \brief Expects the analog configuration of a tamper pin through \ref Gpio_Init (port clock,
 *        analog mode, no pull).
 *
 * \param gpioPort [in]: Expected GPIO port
 * \param gpioPin  [in]: Expected GPIO pin
 */
static void UtTamp_Expect_AnalogPin( gpio_PortId_t gpioPort, gpio_PinId_t gpioPin )
{
    utTamp_ExpectedGpio                = (gpio_Config_t){ 0 };
    utTamp_ExpectedGpio.PortId         = gpioPort;
    utTamp_ExpectedGpio.PinId          = gpioPin;
    utTamp_ExpectedGpio.PinMode        = GPIO_PIN_MODE_ANALOG;
    utTamp_ExpectedGpio.PinPull        = GPIO_PIN_PULL_NONE;
    utTamp_ExpectedGpio.PinSpeed       = GPIO_PIN_SPEED_LOW;
    utTamp_ExpectedGpio.PinOutType     = GPIO_PIN_OUTPUT_PUSHPULL;
    utTamp_ExpectedGpio.PinAltFunction = GPIO_ALT_FUNC_0;
    utTamp_ExpectedGpio.PinActiveLevel = GPIO_PIN_LEVEL_HIGH;

    Gpio_Init_ExpectAndReturn( &utTamp_ExpectedGpio, GPIO_REQUEST_OK );
}


/**
 * \brief Fills an external tamper configuration on PC13 (TAMP_IN1 / RTC_TAMP1), passive.
 *
 * \param tamperConfig  [out]: Configuration to fill
 * \param trigger       [in]: Trigger
 * \param filterSamples [in]: Filter sample count
 */
static void UtTamp_Fill_ExternalConfig( tamp_ExternalConfig_t * const tamperConfig,
                                        tamp_Trigger_t trigger,
                                        tamp_FilterSamples_t filterSamples )
{
    tamperConfig->Trigger       = trigger;
    tamperConfig->FilterSamples = filterSamples;
    tamperConfig->FilterFreq    = TAMP_FILTER_FREQ_DIV_32768;
    tamperConfig->Precharge     = TAMP_PRECHARGE_1_CYCLE;
    tamperConfig->Active        = TAMP_FUNCTION_INACTIVE;
    tamperConfig->InputPin      = TAMP_IN1_PIN_PC13;
    tamperConfig->OutputPin     = TAMP_OUT_PIN_UNUSED;
}


/**
 * \brief Sets a tamper flag as the hardware does (TAMP_SR, the older RTC RTC_ISR).
 *
 * \param flagMask [in]: Flag of the flag register of the variant
 */
static void UtTamp_Set_Flag( uint32_t flagMask )
{
#if defined(TAMP_LINE_RTC_TAMPER)
    RTC->ISR |= flagMask;
#else
    TAMP->SR |= flagMask;
#endif
}


/** Tamper callback of the tests: remembers the mask and counts the calls. */
static void UtTamp_TamperCallback( tamp_TamperMask_t tamperMask )
{
    utTamp_CbMask = tamperMask;
    utTamp_CbCnt++;
}
