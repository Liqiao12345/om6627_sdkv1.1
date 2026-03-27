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
 * @brief    ble simple app without rtos main entry
 * @details  ble simple app without rtos main entry
 * @version
 *
 * Version 1.0
 *  - Initial release
 *
 * @{
 */


/*******************************************************************************
 * INCLUDES
 */
#include "bsp.h"
#include "om_driver.h"
#include "evt_timer.h"
#include "pm.h"
#include "nvds.h"
#include "omble.h"
#include "obc.h"
#include "ob_config.h"
#include "om_log.h"
#include "app_common.h"

#if (CONFIG_SHELL)
#include "shell.h"
#endif

/* 周期性工作的定时器.
做主机时是30ms的软定时器，主要是为了30ms发一包数据，在扫描、连接的时候闪灯的间隔是500ms间隔。
做从机时，未连接的时候是500ms闪灯，断开之后也是500ms闪灯。
不管做主机还是做从机都有喂狗的动作。 */
static evt_timer_t evt_timer_periodic_work; 

/*********************************************************************
 * EXTERN FUNCTIONS
 */
void app_adv_init();
void app_sec_init();
void service_common_init(void);
void app_om_dfu_init(void);
void ancs_client_init(void);
void app_media_hid_init(void);
void app_tspp_init(void);
void app_wechat_lite_init();
void app_om_cgms_init(void);
void app_om_bms_init(void);

void app_shell_proc(void);
extern void app_shell_init(void);
extern void ob_smp_config_allroles_sc(void);

/*********************************************************************
 * LOCAL FUNCTIONS
 */
/* 软定时器，定时查询处于什么状态，广播状态，连接状态，还是控制状态 */
static void evt_timer_periodic_work_handler(evt_timer_t *timer, void *param)
{
	if(machine_workmode == ms_master) { // 如果是做为主机
		static uint8_t cnt = 0; // 这个计数器用于在扫描或者连接的时候指示灯的颜色切换。
   
//		OM_LOG(OM_LOG_INFO, "machine_status=%d\n", machine_status);
		switch(machine_status) { 
			case ms_scanning: // 如果是扫描状态，红灯跟绿灯间隔闪烁
				cnt ++;
				
				if(cnt % 2) {
					led_set_itf(GPIO_LEVEL_LOW, GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH);
				}  else {
					led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_LOW, GPIO_LEVEL_HIGH);
				}
			break;
            
			case ms_connecting: // 如果是连接状态，蓝灯跟绿灯间隔闪烁
				cnt ++;
				
				if(cnt % 2) { 
					led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH, GPIO_LEVEL_LOW);
				} else { 
					led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_LOW, GPIO_LEVEL_HIGH);
				}
			break;
                
			case ms_ctrl: // 如果是LED灯控制状态，则可以把相应的控制数据发给从机，同时主机也做出相应的LED动作控制

			break;
		}
	} else { 
		static uint8_t tmp = 0;
		tmp = tmp ^ 0;
		switch(machine_status) {
			case ms_idle: // 如果是刚上电的时候，空闲状态，闪红灯，表示在广播
				if(tmp % 2)
					led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH);
				else
					led_set_itf(GPIO_LEVEL_LOW, GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH);
			break;
			
			case ms_disconnected: // 如果是断开连接的，闪蓝灯表示在广播
				if(tmp % 2)
					led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH);
				else
					led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_HIGH, GPIO_LEVEL_LOW);
			break;
            
//			case ms_connected: // 因为连接上之后会，接收控制数据，所以不能在定时器里面闪灯，否则灯的状态会不对。
//			break;
		}
	}

//	drv_wdt_keep_alive(); // 喂狗，喂狗，喂狗，，不然会看门狗复位
}

// 回连事件回调函数
static void re_connect_evt_handler(void)
{
	uint32_t err = OB_ERROR_NO_ERR;
	
	evt_clear(MASTER_RECONNCET_EVT_ID); // 清除事件标志
	
	err = app_conn_start((uint8_t *)&disconnect_addr[re_connect_cnt][0], 5, NULL); // 连接设备			
	log_debug("re_connect_evt_handler,slave type=%d, addr=%02x %02x %02x %02x %02x %02x ,re_connect_cnt=%d,err=0x%02x\n", 
						disconnect_addr[re_connect_cnt][0], disconnect_addr[re_connect_cnt][6], 
						disconnect_addr[re_connect_cnt][5], disconnect_addr[re_connect_cnt][4], 
						disconnect_addr[re_connect_cnt][3], disconnect_addr[re_connect_cnt][2], 
						disconnect_addr[re_connect_cnt][1], re_connect_cnt, err);
	
	re_connect_cnt ++; // 回连一个就自增1，避免一直值对一个断开设备进行连接，如果某个设备坏了而又一直连不上他，那后面的数据就无法回连。
	if(re_connect_cnt >= disconnect_cnt)
		re_connect_cnt = 0;
}

// 扫描连接事件回调函数
static void scan_connect_evt_handler(void)
{
	uint32_t res;
	
	evt_clear(SCAN_CONNCET_EVT_ID); // 清除事件标志

	if(machine_status == ms_scanning) // 如果是扫描状态
	{
		res = app_scan_start(1); // 开启1秒钟超时扫描
		if (res == OB_ERROR_NO_ERR) {
			log_debug("...Starting scan, timeout %d s\n", 1);
		} else {
			machine_status = ms_scanning; // 设置为扫描状态
			evt_set(SCAN_CONNCET_EVT_ID); // 重新发事件开始扫描
			
			log_debug("...Starting scan failed, error code = 0x%04X\n", res);
		}
	}
	else if(machine_status == ms_connecting) // 如果是连接状态
	{
		if(get_devinfo_connct() != 0)
		{
			// 如果还没有连接完设备，则继续扫描
			if(connected_bitmask != CONNECT_LAMP_BITMASK)
			{
				machine_status = ms_scanning; // 设置为扫描状态
				evt_set(SCAN_CONNCET_EVT_ID); // 重新发事件开始扫描
			}
		}
	}
}

static void drv_gpio_isr_handler(void *om_gpio, drv_event_t event, void *int_status, void *gpio_data)
{
//	OM_LOG(OM_LOG_INFO, "gpio: 0x%08X\n", (uint32_t)int_status);
	
	if((uint32_t)int_status & BITMASK(PAD_BUTTON_0))
	{
		OM_LOG(OM_LOG_INFO, "gpio isr,machine workmode change need reset.\n");
		drv_pmu_reset(PMU_REBOOT_FROM_SOFT_RESET);
	}
	else if((uint32_t)int_status & BITMASK(PAD_BUTTON_1))
	{
		
	}
	else if((uint32_t)int_status & BITMASK(PAD_BUTTON_2))
	{
	
	}
	else if((uint32_t)int_status & BITMASK(PAD_BUTTON_3))
	{
	
	}
}

static void example_pin_wakeup_isr_handler(void *om_reg, drv_event_t event, void *int_status, void *data)
{
	OM_LOG(OM_LOG_INFO, "pin wakeup: 0x%08X\n", (uint32_t)int_status);
}

__RAM_CODES("APP")
static void example_pm_sleep_notify_handler(pm_sleep_state_t sleep_state, pm_status_t power_status)
{
	switch(sleep_state)
	{
		case PM_SLEEP_ENTRY:
		break;

		case PM_SLEEP_LEAVE_TOP_HALF:
		break;

		case PM_SLEEP_LEAVE_BOTTOM_HALF:
		break;

		default:
		break;
	}
}

extern uint8_t local_addr[];

static void efuse_uid_read(void)
{
#define UUID_BIT_IN_EFUSE_SIZE      48U
#define UUID_BIT_IN_EFUSE_POS       64U
	
	uint8_t uid[UUID_BIT_IN_EFUSE_SIZE / 8] = {0};
	
	drv_efuse_init();
	drv_efuse_read((UUID_BIT_IN_EFUSE_POS / 8), uid, (UUID_BIT_IN_EFUSE_SIZE / 8));
	
	om_log(OM_LOG_INFO, "efuse uid:");
	for(uint8_t i = 0; i < 6; i ++)
	{
		om_log(OM_LOG_INFO, "%02x ", uid[i]);
	}
	om_log(OM_LOG_INFO, "\n");

	memcpy(local_addr, uid, 6);
	ob_gap_addr_set(OB_ADV_ADDR_TYPE_PUBLIC, uid);
}

/*******************************************************************************
 * STATIC FUNCTIONS
 */
static void ble_init(void)
{
	// BLE initialization
	struct ob_stack_param param = {
		.max_connection         = OB_LE_HOST_CONNECTION_NB,
		.max_ext_adv_set        = OB_LE_HOST_ADV_SET_NUM,
		.max_att_mtu            = OB_LE_HOST_ATT_MTU,
		.max_gatt_serv_num      = OB_LE_HOST_MAX_GATT_SERV_NUM,
		.max_gatt_write_cache   = OB_LE_HOST_ATT_WRITE_CACHE_SIZE,
		.smp_sc_support         = OB_LE_HOST_SC_PAIRING,
	};
	if(machine_workmode == ms_master) {
		ob_smp_config_allroles_sc();
	}
	omble_init(&param);
	
	// Init advertising module
	app_adv_init();
	// Init secure module
	app_sec_init();
	// Init gatt service common
	service_common_init();
	// Init DFU service
	app_om_dfu_init();
	// Init ancs client
	ancs_client_init();
	// Init tspp
	app_tspp_init();
	
	app_conn_init();
	app_scan_init();
	app_gatt_client_init();
	
	// Init wechat service
	app_wechat_lite_init();
}

static void oele_init(void)
{
	if(machine_workmode == ms_master) { // 如果是主机模式
		machine_status = ms_scanning; // 主机上电就开始扫描
		evt_callback_set(SCAN_CONNCET_EVT_ID, scan_connect_evt_handler); // 注册主机扫描事件
		evt_callback_set(MASTER_RECONNCET_EVT_ID, re_connect_evt_handler); // 注册主机回连事件
		
		evt_set(SCAN_CONNCET_EVT_ID); // 设置扫描事件，开始扫描 
	}
	
	evt_timer_set(&evt_timer_periodic_work, 500, EVT_TIMER_REPEAT, evt_timer_periodic_work_handler, NULL);

	// example: sleep
	pm_sleep_enable(true);
	pm_sleep_notify_user_callback_register(example_pm_sleep_notify_handler);

	drv_gpio_register_isr_callback(OM_GPIO0, drv_gpio_isr_handler);

	// example: pin wakeup
	drv_pmu_wakeup_pin_set(PAD_BUTTON_0, PMU_PIN_WAKEUP_LOW_LEVEL);
	drv_pmu_wakeup_pin_set(PAD_BUTTON_1, PMU_PIN_WAKEUP_LOW_LEVEL);
	drv_pmu_wakeup_pin_set(PAD_BUTTON_2, PMU_PIN_WAKEUP_LOW_LEVEL);
	drv_pmu_wakeup_pin_set(PAD_BUTTON_3, PMU_PIN_WAKEUP_LOW_LEVEL);
	drv_pmu_wakeup_pin_register_callback(example_pin_wakeup_isr_handler);
}

void shell_trigger(void)
{
//	vEvtEventHandler();
}

__RAM_CODES("APP")
static void main_schedule(void)
{
	drv_rf_txrx_pin_enable(true, 1);
	
	while(1) {
		// event schedule handle
		evt_schedule();
	
		// process shell command
		app_shell_proc();

		OM_CRITICAL_BEGIN();
		// no event, try low power
		if(evt_get_all() == 0) {
			pm_power_manage();
		}
		OM_CRITICAL_END();
	};
}

#if (RTE_PMU_POF_REGISTER_CALLBACK)
static void pmu_pof_isr_callback(void *om_pmu, drv_event_t event, void *voltage, void *mode)
{
	OM_LOG(OM_LOG_WARN, "PMU POF event occured, voltage: [%d], mode: [%d]", (uint32_t)voltage, (uint32_t)mode);
}
#endif


/*******************************************************************************
 * PUBLIC FUNCTIONS
 */
int main(void)
{
	// Disable WDT
	drv_wdt_init(0);

	// Init internal flash
	flash_config_t config = {
		.clk_div    = 0,
		.delay      = FLASH_DELAY_AUTO,
		.read_cmd   = FLASH_FAST_READ_QIO,
		.write_cmd  = FLASH_PAGE_PROGRAM,
		.spi_mode   = FLASH_SPI_MODE_0,
	};
	drv_flash_init(OM_FLASH0, &config);
		
//	drv_wdt_keep_alive();

	// Init board
	board_init();

	// Init RF
	drv_rf_init();

	// Init NVDS
	nvds_init(0);
	
	// Init evt and evt timer
	evt_init();
	evt_timer_init();
	
	app_shell_init();
	
	efuse_uid_read();

	// pmu pof enable
	#if (RTE_PMU_POF_REGISTER_CALLBACK)
	drv_pmu_pof_register_callback(pmu_pof_isr_callback);
	#endif
	drv_pmu_pof_enable(true, PMU_POF_VOLTAGE_2P5V, PMU_POF_INT_NEG_EDGE);

	// Init Power management
	pm_init();
	
//	if(0 == drv_gpio_read(OM_GPIO0, BITMASK(PAD_BUTTON_0)))
//	{
//		machine_workmode = ms_master;
//		OM_LOG(OM_LOG_INFO, "power on init,machine_workmode = ms_master\n");
//	}
//	else
//	{
//		machine_workmode = ms_slave;
//		OM_LOG(OM_LOG_INFO, "power on init,machine_workmode = ms_slave\n");
//	}

	// Init BLE
	ble_init();

	// Init other elements
	oele_init();
	
	// Main loop
	main_schedule();
}

/** @} */
