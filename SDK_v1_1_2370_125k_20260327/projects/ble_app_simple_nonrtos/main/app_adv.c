/* ----------------------------------------------------------------------------
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 * -------------------------------------------------------------------------- */

/**
 * @version
 * Version 1.0
 *  - Initial release
 *
 * @{
 */

/*******************************************************************************
 * INCLUDES
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "om_driver.h"
#include "omble.h"
#include "app_common.h"
#include "om_log.h"
#include "bsp.h"
#include "evt_timer.h"

/*******************************************************************************
 * MACROS
 */
#define log_debug(...) om_log(OM_LOG_INFO, ##__VA_ARGS__)
#define hexdump(d, l) do{for(int i=0;i<l;i++)log_debug("%02X ", ((uint8_t*)d)[i]);log_debug("\n");}while(0);

#define DIRECT_ADV		1

/*******************************************************************************
 * LOCAL VARIABLES
 */
const static int  app_gap_appearance = 0x03C2;
/// Advertise data
uint8_t sdata[] = {
	/* Flags: BLE limited discoverable mode and BR/EDR not supported */
	0x02, 0x01, 0x06,
	/* incomplete list of service class UUIDs: (0x1812) */
	0x03, 0x02, 0x12, 0x18,
	/* incomplete list of service class UUIDs: (0xFEE7) */
	0x03, 0x02, 0xE7, 0xFE,
	/* Apperance */
	0x03, 0x19, app_gap_appearance & 0xff, (app_gap_appearance>>8) & 0xff,
	/* Complete Local Name */
	12, 0x09,
	'O','M','6','6','2','7','-','1','2','5','K', // 设备名称注意service_common.h里面的 #define GAP_DEVICE_NAME   "OM6629 Simple" 苹果手机这2个要一致
};

uint8_t local_addr[] = { 0x01, 0xA1, 0x27, 0x66, 0xBF, 0x01 };
static ob_gap_addr_t peer_addr = {1, { 0xCC, 0xCC, 0xCC, 0xCC, 0xCC, 0xCC} };
ob_gap_addr_t last_conn;
static ob_adv_param_t adv_param;
static ob_data_t adv_data = { sdata, sizeof(sdata) };
static ob_data_t scan_rsp_data = { sdata, sizeof(sdata) };

/*******************************************************************************
 * LOCAL FUNCTIONS
 */
volatile uint8_t conn_flag = 0;

void ob_gap_direct_adv_start(void);

extern uint32_t ble_sec_bd_addr_set(uint8_t adv_idx, ob_gap_addr_t *p_addr);

static evt_timer_t example_evt_timer_re_adv;
evt_timer_t example_evt_timer_reset;

static void example_evt_timer_re_adv_handler(evt_timer_t *timer, void *param)
{	
	ob_gap_adv_start(0, &adv_param, &adv_data, &scan_rsp_data);
}

static void example_evt_timer_reset_handler(evt_timer_t *timer, void *param)
{
	drv_pmu_reset(PMU_REBOOT_FROM_SOFT_RESET);
}

/**
 *******************************************************************************
 * @brief  BLE event process callback
 * @param[in] evt_id  event id
 * @param[in] evt     event parameters
 *******************************************************************************
 */
static void app_adv_event_cb(uint16_t evt_id, const omble_evt_t *evt)
{
	uint8_t conected_flag = 0;
	uint32_t err = OB_ERROR_NO_ERR;
	
	if (evt_id == OB_GAP_EVT_CONNECTED) {
		log_debug("adv OB_GAP_EVT_CONNECTED(%d): %d\n", evt->gap.conn_idx, evt->gap.connected.adv_idx);
		memcpy(&last_conn, &evt->gap.connected.peer_addr, sizeof(ob_gap_addr_t));

		if(machine_workmode == ms_master) { 
			for(uint8_t i = 0; i < CONNECT_LAMP_NUMS; i ++) { // 循环查找，看这个地址的设备是否已经被连上了
				if(0 == memcmp((uint8_t *)&connected_addr[i][0], &last_conn, 7)) { // 对比地址，看是否连接过，如果连接过则直接返回
					memset((uint8_t *)&connected_addr[i][0], 0x00, 7); // 可能会存在多个同样的地址，页就是被多次连接过，所以需要清理掉
					conected_flag = 1; // 连接过标志
					
					disconnect_flag = 0;
				}
			}

			memcpy((uint8_t *)&connected_addr[evt->gap.conn_idx][0], &last_conn, 7); // 保存连接上的设备地址
			
			if(0 == conected_flag) {
				app_gatt_client_discover_all(evt->gap.conn_idx);
			} else {
				extern void connect_manerge(const omble_evt_t *evt);
				connect_manerge(evt);
			}
		} else {
			machine_status = ms_connected; // 已连接状态，亮绿灯

			led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_LOW, GPIO_LEVEL_HIGH);

			conn_flag = 1; // 标志置1，用于断开之后发直连广播
			
//			ob_gap_data_length_update(evt->gap.conn_idx, 251, 0x2000);
//			ob_gattc_mtu_req(evt->gap.conn_idx);
			ob_gap_phys_t phys = {0, 0, 1};
			ob_gap_phy_update(evt->gap.conn_idx, phys, phys);

			evt_timer_del(&example_evt_timer_re_adv);
		}
	} else if (evt_id == OB_GAP_EVT_DISCONNECTED) {
		if(machine_workmode == ms_master) { 
//			ob_gap_adv_start(0, &adv_param, &adv_data, &scan_rsp_data); // 如果是手机断开的，则要发广播

			connected_bitmask &= ~(0x01 << evt->gap.conn_idx); // 断开连接，相应的bit要清零
				
			log_debug("adv OB_GAP_EVT_DISCONNECTED(%d): 0x%02X,connected_bitmask = 0x%04x\n", 
								evt->gap.conn_idx, evt->gap.disconnected.reason, connected_bitmask);
				
			log_debug("conn_idx=%d,type=%d,connected_addr=%02X:%02X:%02X:%02X:%02X:%02X\n", 
								evt->gap.conn_idx, connected_addr[evt->gap.conn_idx][0],
								connected_addr[evt->gap.conn_idx][6],connected_addr[evt->gap.conn_idx][5],
								connected_addr[evt->gap.conn_idx][4],connected_addr[evt->gap.conn_idx][3],
								connected_addr[evt->gap.conn_idx][2],connected_addr[evt->gap.conn_idx][1]);
			
			for(uint8_t i = 0; i < CONNECT_LAMP_NUMS; i ++) { // 循环查找
				// 如果断开连接地址数组里面的地址与当前断开的地址能对上，说明该地址已经保存了，直接返回
				if(0 == memcmp((uint8_t *)&disconnect_addr[i][0], (uint8_t *)&connected_addr[evt->gap.conn_idx][0], 7))
					continue;
			}
		
			// 否则这个断开的设备地址就要保存到断开地址数组去
			memcpy((uint8_t *)&disconnect_addr[disconnect_cnt][0], (uint8_t *)&connected_addr[evt->gap.conn_idx][0], 7);
		
			log_debug("disconnect_cnt=%d,disconnect addr=%02X %02X %02X %02X %02X %02X\n", disconnect_cnt,
							disconnect_addr[disconnect_cnt][6],disconnect_addr[disconnect_cnt][5],
							disconnect_addr[disconnect_cnt][4],disconnect_addr[disconnect_cnt][3],
							disconnect_addr[disconnect_cnt][2],disconnect_addr[disconnect_cnt][1]);

			if(0 == disconnect_flag)
			{
				disconnect_cnt ++; // 断开个数加1
				disconnect_flag = 1; // 设置有设备断开标志
				
				evt_set(MASTER_RECONNCET_EVT_ID); // 设置重连事件
			}
		} else {
			log_debug("adv OB_GAP_EVT_DISCONNECTED(%d): 0x%02X\n", evt->gap.conn_idx, evt->gap.disconnected.reason);
			machine_status = ms_disconnected; // 断开状态
			ob_gap_direct_adv_start();
			conn_flag = 0;
			evt_timer_set(&example_evt_timer_re_adv, 60 * 1000, EVT_TIMER_ONE_SHOT, example_evt_timer_re_adv_handler, NULL);
			evt_timer_set(&example_evt_timer_reset, 180 * 1000, EVT_TIMER_ONE_SHOT, example_evt_timer_reset_handler, NULL); 
		}
	} else if (evt_id == OB_GAP_EVT_ADV_STATE_CHANGED) {
		log_debug("OB_GAP_EVT_ADV_STATE_CHANGED(%d), reason:%d\n", evt->gap.adv_state_changed.adv_idx,evt->gap.adv_state_changed.state);
			
		if(machine_workmode == ms_master) { 
			if (evt->gap.adv_state_changed.state == OB_GAP_ADV_ST_STARTED) {
				if (!app_get_conn_num_get()) {
					log_debug("Warning: Not resource for advertising\n");
				}
			} else if (evt->gap.adv_state_changed.state == OB_GAP_ADV_ST_STOPPED_BY_USER) {
				app_get_conn_num_put();
			}
		} else {
			if(evt->gap.adv_state_changed.state == 3)
			{
				conn_flag = 0;
				adv_param.peer_addr = &peer_addr;
				adv_param.adv_properties = OB_ADV_PROP_LEGACY_IND;
				ob_gap_adv_start(0, &adv_param, &adv_data, &scan_rsp_data);
			}
		}
	} else if (evt_id == OB_GAP_EVT_SCAN_REQ_RECV) {
		if(machine_workmode == ms_slave) { 
			log_debug("OB_GAP_EVT_SCAN_REQ_RECV %d:  %d %02X:%02X:%02X:%02X:%02X:%02X\n",
								evt->gap.scan_req_recv.adv_idx,
								evt->gap.scan_req_recv.addr.addr_type,
								evt->gap.scan_req_recv.addr.addr[0],
								evt->gap.scan_req_recv.addr.addr[1],
								evt->gap.scan_req_recv.addr.addr[2],
								evt->gap.scan_req_recv.addr.addr[3],
								evt->gap.scan_req_recv.addr.addr[4],
								evt->gap.scan_req_recv.addr.addr[5]);
		}
	} else {
		
	}
}

/*******************************************************************************
 * PUBLIC FUNCTIONS
 */
/**
 *******************************************************************************
 * @brief  Init advertising module
 *******************************************************************************
 */
void app_adv_init(void)
{
	ob_event_callback_reg(app_adv_event_cb);

	#include "obc_cc.h"
	adv_param.own_addr_type = OB_ADV_ADDR_TYPE_RANDOM;
#if (TEST_RF_RATE == TEST_RF_RATE_125K)
	obcc.coded_phy_500k = false;
	adv_param.prim_phy = OB_ADV_PHY_CODED;
	adv_param.secd_phy = OB_ADV_PHY_CODED;
#elif (TEST_RF_RATE == TEST_RF_RATE_500K)
	obcc.coded_phy_500k = true;
	adv_param.prim_phy = OB_ADV_PHY_CODED;
	adv_param.secd_phy = OB_ADV_PHY_CODED;
#elif (TEST_RF_RATE == TEST_RF_RATE_1M)
	adv_param.prim_phy = OB_ADV_PHY_1M;
	adv_param.secd_phy = OB_ADV_PHY_1M;
#else
	adv_param.prim_phy = OB_ADV_PHY_2M;
	adv_param.secd_phy = OB_ADV_PHY_2M;
#endif
	adv_param.tx_pwr = 0;
	adv_param.filter_policy = OB_ADV_FILTER_NONE;
	adv_param.prim_ch_map = OB_ADV_CH_ALL;
	adv_param.prim_intv_min = 80; // 80 * 1.25 = 100ms
	adv_param.prim_intv_max = 240; // 240 * 1.25 = 300ms
	adv_param.local_addr = local_addr;
	adv_param.peer_addr = &peer_addr;
	// adv_param.adv_properties = OB_ADV_PROP_EXT_CONN_NONSCAN;
	// adv_param.adv_properties = OB_ADV_PROP_LEGACY_DIRECT_IND_HIGH;
	// adv_param.adv_properties = OB_ADV_PROP_EXT_NONCONN_SCAN;

	if(machine_workmode == ms_slave) {
#if ((TEST_RF_RATE == TEST_RF_RATE_125K) || (TEST_RF_RATE == TEST_RF_RATE_500K))
		adv_param.adv_properties = OB_ADV_PROP_EXT_CONN_NONSCAN;
#endif
		
#ifdef DIRECT_ADV //ֱ 直连广播
		if(1 == conn_flag) {
			adv_param.peer_addr = &peer_addr;
			adv_param.adv_properties = OB_ADV_PROP_LEGACY_DIRECT_IND_HIGH;
			uint32_t err=ob_gap_adv_start(0, &adv_param, NULL, NULL);
			
			return;
		}
#endif 
	}
//	adv_param.adv_properties = OB_ADV_PROP_LEGACY_IND;
	ob_gap_adv_start(0, &adv_param, &adv_data, &scan_rsp_data);
}

/**
 *******************************************************************************
 * @brief  Start advertising
 * @param[in] adv_index  index
 *******************************************************************************
 */
uint32_t app_adv_start(int adv_index, int adv_prop)
{
	if (adv_index >= OB_LE_HOST_ADV_SET_NUM) {
		return OB_ERROR_INSUFFICIENT_RESOURCES;
	}
	if (!app_get_conn_num_get()) {
		return OB_ERROR_INSUFFICIENT_RESOURCES;
	} else {
		app_get_conn_num_put();
	}
	adv_param.own_addr_type = OB_ADV_ADDR_TYPE_RANDOM;
	adv_param.prim_phy = OB_ADV_PHY_1M;
	adv_param.secd_phy = OB_ADV_PHY_1M;
	adv_param.tx_pwr = 0;
	adv_param.filter_policy = OB_ADV_FILTER_NONE;
	adv_param.prim_ch_map = OB_ADV_CH_ALL;
	adv_param.prim_intv_min = 0x40;
	adv_param.prim_intv_max = 0x80;
//	local_addr[0] =  adv_index;
	adv_param.local_addr = local_addr;
	adv_param.peer_addr = &peer_addr;
	adv_param.adv_properties = adv_prop;
//	adv_data.data[adv_idx_off] = '0' + adv_index;
	uint32_t res = ob_gap_adv_start(adv_index, &adv_param, &adv_data, NULL);
	return res;
}

/**
 *******************************************************************************
 * @brief  stop advertising
 * @param[in] adv_index  index
 *******************************************************************************
 */
uint32_t app_adv_stop(int adv_index)
{
	uint32_t res = ob_gap_adv_stop(adv_index);
	return res;
}

void ob_gap_direct_adv_start(void)
{
	uint32_t err;
	
	if(1 == conn_flag)
	{
		adv_param.peer_addr = &last_conn;
		adv_param.adv_properties = OB_ADV_PROP_LEGACY_DIRECT_IND_HIGH;
		err=ob_gap_adv_start(0, &adv_param, NULL, NULL);
		log_debug("dir adv master addr=%02x %02x %02x %02x %02x %02x \n", 
								last_conn.addr[0],last_conn.addr[1], last_conn.addr[2], 
								last_conn.addr[3],last_conn.addr[4], last_conn.addr[5]);
	}
}

/** @} */
