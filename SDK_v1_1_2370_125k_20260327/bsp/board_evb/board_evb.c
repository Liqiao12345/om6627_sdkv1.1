/* ----------------------------------------------------------------------------
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 * -------------------------------------------------------------------------- */

/**
 * @defgroup DOC DOC
 * @ingroup  DOCUMENT
 * @brief    EVB board pin define
 * @details  EVB board pin define
 *
 * @version
 * Version 1.0
 *  - Initial release
 *
 * @{
 */

/*******************************************************************************
 * INCLUDES
 */
#include "RTE_driver.h"
#include "om_driver.h"
#include "board_evb.h"


/*******************************************************************************
 * MACROS
 */
/* see @pmu_32k_sel_t, selection in RC32K/XTAL32K/DIV from XTAL32M */
#define BOARD_32K_SELECT            PMU_32K_SEL_RC

volatile uint8_t machine_status = ms_idle; // 系统状态，用于判断系统要执行什么动作
volatile uint8_t machine_workmode = ms_master; // 工作模式，区分是主机还是从机

volatile uint8_t disconnect_addr[CONNECT_LAMP_NUMS + 3][7] = {0}; // 断开连接之后，把断开连接的设备的conn_idx和地址拷贝到这里，方便回连
volatile uint8_t disconnect_flag = 0; // 断开连接标志，为1表示有设备断开了，全部回连上之后清零
volatile uint8_t disconnect_cnt = 0; // 断开连接设备的个数计数器
volatile uint8_t re_connect_cnt = 0; // 重连计数器，如果回连上或者是连接超时，还有其他设备需要回连的就发起下一个连接，不要一直只对同一个设备回连

volatile uint8_t connected_addr[CONNECT_LAMP_NUMS + 3][7] = {0}; // 保存已经连接了的设备的地址，用于判断该设备是否已经被连接
volatile uint8_t connect_id = 0; // 扫描到广播包里面的id号，用于发起连接

volatile uint16_t connected_bitmask = 0x0000; // 已经连接了的设备，设备对应一个bit

/*******************************************************************************
 * CONSTANTS
 */
static const pin_config_t pin_config[] = {
    #if (RTE_UART1)
    {PAD_UART1_TXD, {PINMUX_PAD5_UART1_TRX_CFG}, PMU_PIN_MODE_PU, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_UART1_RXD, {PINMUX_PAD6_UART1_RX_CFG},  PMU_PIN_MODE_PU, PMU_PIN_DRIVER_CURRENT_NORMAL},
    #endif

    #if (defined(PAD_RF_TXEN) && defined(PAD_RF_RXEN))
    {PAD_RF_RXEN, {PINMUX_PAD13_RX_EXT_PD_CFG}, PMU_PIN_MODE_PP, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_RF_TXEN, {PINMUX_PAD12_TX_EXT_PD_CFG}, PMU_PIN_MODE_PP, PMU_PIN_DRIVER_CURRENT_NORMAL},
    #endif

    {PAD_LED_RED,   {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PP, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_LED_GREEN, {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PP, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_LED_BLUE,  {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PP, PMU_PIN_DRIVER_CURRENT_NORMAL},

    {PAD_TEST_1,    {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PP, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_TEST_2,    {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PP, PMU_PIN_DRIVER_CURRENT_NORMAL},

    {PAD_BUTTON_0, {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PU, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_BUTTON_1, {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PU, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_BUTTON_2, {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PU, PMU_PIN_DRIVER_CURRENT_NORMAL},
    {PAD_BUTTON_3, {PINMUX_GPIO_MODE_CFG}, PMU_PIN_MODE_PU, PMU_PIN_DRIVER_CURRENT_NORMAL},
};

static const gpio_config_t gpio_config[] = {
    {OM_GPIO0, PAD_LED_RED,    GPIO_DIR_OUTPUT, LED_OFF_LEVEL, GPIO_TRIG_NONE},
    {OM_GPIO0, PAD_LED_GREEN,  GPIO_DIR_OUTPUT, LED_OFF_LEVEL, GPIO_TRIG_NONE},
    {OM_GPIO0, PAD_LED_BLUE,   GPIO_DIR_OUTPUT, LED_OFF_LEVEL, GPIO_TRIG_NONE},

    {OM_GPIO0, PAD_TEST_1,     GPIO_DIR_OUTPUT, LED_OFF_LEVEL, GPIO_TRIG_NONE},
    {OM_GPIO0, PAD_TEST_2,     GPIO_DIR_OUTPUT, LED_OFF_LEVEL, GPIO_TRIG_NONE},

    {OM_GPIO0, PAD_BUTTON_0, GPIO_DIR_INPUT,  LED_OFF_LEVEL, GPIO_TRIG_RISING_FAILING_EDGE},
    {OM_GPIO0, PAD_BUTTON_1, GPIO_DIR_INPUT,  LED_OFF_LEVEL, GPIO_TRIG_FALLING_EDGE},
    {OM_GPIO0, PAD_BUTTON_2, GPIO_DIR_INPUT,  LED_OFF_LEVEL, GPIO_TRIG_FALLING_EDGE},
    {OM_GPIO0, PAD_BUTTON_3, GPIO_DIR_INPUT,  LED_OFF_LEVEL, GPIO_TRIG_FALLING_EDGE},
};

void led_set_itf(uint8_t red, uint8_t green, uint8_t blue)
{
    drv_gpio_write(OM_GPIO0, BITMASK(PAD_LED_RED), red);
    drv_gpio_write(OM_GPIO0, BITMASK(PAD_LED_GREEN), green);
    drv_gpio_write(OM_GPIO0, BITMASK(PAD_LED_BLUE), blue);
}

/*******************************************************************************
 * PUBLIC FUNCTIONS
 */
void board_init(void)
{
    // Use DCDC
    drv_pmu_dcdc_enable(true);

    /* Change xtal 32m params & startup */
    // drv_pmu_xtal32m_change_param(37);
    drv_pmu_xtal32m_startup();
	
    drv_pmu_syspll_power_enable(true);
    drv_rcc_cpu_clk_source_set(RCC_CPU_CLK_SOURCE_SYSPLL96M);
    drv_pmu_clk64m_enable(true);
    drv_rcc_periph_clk_source_set(RCC_PERIPH_CLK_SOURCE_XTAL64M);

    /* Change xtal 32k params & select 32K source */
    // drv_pmu_xtal32k_change_param(load_capacitance, drive_current);
    drv_pmu_select_32k(PMU_32K_SEL_RC);

    drv_pin_init(pin_config, sizeof(pin_config) / sizeof(pin_config[0]));
    drv_gpio_init(gpio_config, sizeof(gpio_config) / sizeof(gpio_config[0]));
}


/** @} */
