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
#include "omble.h"
#include "om_driver.h"
#include "app_common.h"
#include "bsp.h"
#include "evt.h"

/*********************************************************************
 * MACROS
 */

/*********************************************************************
 * LOCAL VARIABLES
 */
static struct dev_rec {
	uint8_t addr[6]; // 从机的MAC地址，6字节
	uint8_t addr_type; // 从机的地址类型，连接的时候必须要有这个类型，否则连接不上
	int8_t  rssi;
	uint8_t data_len;
	uint8_t data[31]; // 最多31字节广播数据内容。
} scan_dev_record[20]; // 最多一次扫描20个设备，然后超时之后打印出来扫描到的设备信息
int scan_dev_count; // 扫描到的设备个数

static ob_scanning_param_t param_scan_1m = {
	.scan_type = false,
	.interval = 0x80,
	.window = 0x40,
};

#if ((TEST_RF_RATE == TEST_RF_RATE_125K) || (TEST_RF_RATE == TEST_RF_RATE_500K))
static ob_scanning_param_t param_scan_coded = {
	.scan_type = false,
	.interval = 0x100,
	.window = 0x80,
};
#endif
/*********************************************************************
 * EXTERN FUNCTIONS
 */

/*********************************************************************
 * LOCAL FUNCTIONS
 */
// 从扫描到的设备信息中提取出设备名称
static char *get_name(const char *report, int len)
{
	static char name[32];
	const char *data = report;
	while (len > 0) {
		uint8_t l = *data++; len--;
		if (len < l || l==0) {
			return NULL;
		}
		uint8_t type = *data++; len--;
		if (type == 0x08 || type == 0x09) {
			int name_len = l - 1 < sizeof(name) ? l - 1 : sizeof(name);
			memcpy(name, data, name_len);
			name[name_len] = '\0';
			return name;
		}
		data += l - 1; len -= l - 1;
	}
	return NULL;
}

static void dev_record(const ob_gap_evt_adv_report_t *report)
{
	int min_rssi_idx = 0, min_rssi = 127, rec_idx = -1;

#if ((TEST_RF_RATE == TEST_RF_RATE_125K) || (TEST_RF_RATE == TEST_RF_RATE_500K))

#else
	if(report->report_type.legacy_adv == 0)
		return ; // if extended adv, ignore.
#endif
	
	for (int i = 0; i < scan_dev_count; i++) {
		if (min_rssi > scan_dev_record[i].rssi) {
			min_rssi = scan_dev_record[i].rssi;
			min_rssi_idx = i;
		}
		if (scan_dev_record[i].addr_type == report->addr.addr_type && !memcmp(scan_dev_record[i].addr, &report->addr.addr, 6) &&
						scan_dev_record[i].data_len == report->data_len &&
						!memcmp(scan_dev_record[i].data, report->data, report->data_len)) {
			rec_idx = i;
			break;
		}
	}
	if (rec_idx == -1) {
		if (scan_dev_count < (int)(sizeof(scan_dev_record) / sizeof(scan_dev_record[0]))) {
			rec_idx = scan_dev_count++;
		} else {
			rec_idx = min_rssi_idx;
		}
	}
	memcpy(&scan_dev_record[rec_idx].addr, &report->addr.addr, 6);
	scan_dev_record[rec_idx].addr_type = report->addr.addr_type;
	scan_dev_record[rec_idx].rssi = report->rssi;
	scan_dev_record[rec_idx].data_len = report->data_len < sizeof(scan_dev_record[rec_idx].data) ? \
			report->data_len : sizeof(scan_dev_record[rec_idx].data);
	
#if ((TEST_RF_RATE == TEST_RF_RATE_125K) || (TEST_RF_RATE == TEST_RF_RATE_500K))
	memcpy(scan_dev_record[rec_idx].data, report->data, scan_dev_record[rec_idx].data_len); // adv data length less then 32 bytes
#else
	memcpy(scan_dev_record[rec_idx].data, report->data, scan_dev_record[rec_idx].data_len % 31); // adv data length less then 32 bytes
#endif
}

#if DESIGNATE_SLAVE_ADDR
uint8_t peripheral_addr[CONNECT_LAMP_NUMS + 1][6] = {
0x5e,0x22,0xc4,0xb4,0x27,0xa3,
//0xDA,0x17,0x83,0x3E,0x7A,0x18,
0x00,0x00,0x00,0x00,0x00,0x00,
};
#endif

static void app_scan_event_cb(uint16_t evt_id, const omble_evt_t *evt)
{
	uint32_t err = OB_ERROR_NO_ERR;
	uint8_t type = OB_GATTC_WRITE_CMD;
	
	if (evt_id == OB_GAP_EVT_ADV_REPORT) {
		dev_record(&evt->gap.adv_report);
	} else if (evt_id == OB_GAP_EVT_TIMEOUT) {
		set_shell_busy(NULL);
		log_debug("Scan Finished,scan_dev_count=%d\n", scan_dev_count);

		connect_id = 0; // 清零要连接的设备的id

		for (int i = 0; i < scan_dev_count; i++) {  // 从扫描到的设备列表中循环查找我们要连接的设备
			struct dev_rec *d = &scan_dev_record[i];

			const char *name = get_name((char *)d->data, d->data_len); // 获取扫描到的设备名称
			if ((0 == memcmp(name, "BBQ", 3)) || (0 == memcmp(name, "OM6627-125K", 11))) { // 如果扫描到的设备名称是我们所需要连接的
//			if (0 == memcmp(name, "OM6627-125K", 11)) {
				uint8_t *a = &d->addr[0];
				log_debug("\t%2d.  %d  %02X:%02X:%02X:%02X:%02X:%02X, %4d, %s\n", i + 1, d->addr_type, a[5], a[4], a[3], a[2], a[1], a[0], d->rssi, name);

#if DESIGNATE_SLAVE_ADDR
				for(uint8_t j = 0; j < CONNECT_LAMP_NUMS + 1; j ++)
				{
					if(0 == memcmp(a, &peripheral_addr[j][0], 6))
					{
						connect_id = i + 1; // 把扫描到的id保存起来，在连接的时候要用到
			
						machine_status = ms_connecting; // 设置成连接状态，找到一个是我们需要的设备就连接，不是一次连接多个设备。
						evt_set(SCAN_CONNCET_EVT_ID); // 设置连接事件去做连接处理

						return;
					}
				}
				
				machine_status = ms_scanning; // 设置扫描状态。
				evt_set(SCAN_CONNCET_EVT_ID); // 设置连接事件去做连接处理
#else

				connect_id = i + 1; // 把扫描到的id保存起来，在连接的时候要用到
			
				machine_status = ms_connecting; // 设置成连接状态，找到一个是我们需要的设备就连接，不是一次连接多个设备。
				evt_set(SCAN_CONNCET_EVT_ID); // 设置连接事件去做连接处理
#endif
				return;
			}	
		}
				
		if(connected_bitmask != CONNECT_LAMP_BITMASK) { // 如果没有全部被连接上
			log_debug("connected_bitmask = 0x%04x\n", connected_bitmask);

			for(uint8_t i = 0; i < CONNECT_LAMP_NUMS; i ++) { 
				// 如果还没有连接完设备，则继续扫描
				if((connected_bitmask != CONNECT_LAMP_BITMASK) && (machine_status != ms_ctrl)) { 
					machine_status = ms_scanning; // 设置为扫描状态
					evt_set(SCAN_CONNCET_EVT_ID); // 重新开始扫描
				}
			}

			if(connected_bitmask == CONNECT_LAMP_BITMASK) { // 如果全部连接上了
				machine_status = ms_ctrl; // 设置为控制状态
			}
		}
		else { // 否则还需要继续扫描
			machine_status = ms_scanning; // 设置成连接状态
			evt_set(SCAN_CONNCET_EVT_ID); // 重新发事件开始扫描
		}
	}
}

// 获取设备信息，然后连接
int8_t get_devinfo_connct(void)
{
	uint32_t res;
	uint8_t address[7];
	const char *dev_name;
	uint16_t tout_s = 5; // 连接超时时间为5秒
	
	log_debug("connect_id = %d\n", connect_id);
	if(connect_id == 0)
		return -3;
		
	bool r = app_scan_device_get(connect_id, address, &dev_name); // 获取扫描到的设备的信息
	if (!r) 
	{
		log_debug("Device index %d invalid, scan device first\n", connect_id);
		
		return -1;
	}
	
	res = app_conn_start(address, tout_s, dev_name); // 连接设备
	if (res == OB_ERROR_NO_ERR) 
	{
		const uint8_t *a = address;
		log_debug("Starting connect to (%d) %02X:%02X:%02X:%02X:%02X:%02X  %s, timeout %d s\n",
								connect_id/*a[0]*/, a[6], a[5], a[4], a[3], a[2], a[1], dev_name ? dev_name : "", tout_s);

		return 0;
	} 
	else 
	{
		log_debug("Starting connect failed, error code = 0x%04X\n", res);
		
		return -2;
	}
}

/*******************************************************************************
 * PUBLIC FUNCTIONS
 */
uint32_t app_scan_start(uint8_t timeout)
{
	if (timeout == 0) {
		return OB_ERROR_INVALID_PARAM;
	}
	ob_scan_param_t scan_param = {
		OB_ADV_ADDR_TYPE_RANDOM,
		OB_SCAN_FILTER_BASIC_UNFILTER,
		timeout * 100,
		&param_scan_1m,
#if ((TEST_RF_RATE == TEST_RF_RATE_125K) || (TEST_RF_RATE == TEST_RF_RATE_500K))
		&param_scan_coded,
#else
		NULL,
#endif
	};
	scan_dev_count = 0;
	uint32_t res = ob_gap_scan_start(&scan_param);
	if (res == OB_ERROR_NO_ERR) {
		set_shell_busy("Scanning...Please wait\n");
	}
	return res;
}

bool app_scan_device_get(uint8_t index, uint8_t *address, const char **name)
{
	index--; // number to index
	if (name) {
		*name = NULL;
	}
	if (index >= scan_dev_count) {
		return false;
	} else {
		address[0] = scan_dev_record[index].addr_type;
		memcpy(&address[1], &scan_dev_record[index].addr[0], 6);
		*name = get_name((char *)scan_dev_record[index].data, scan_dev_record[index].data_len);
		return true;
	}
}

void app_scan_init(void)
{
	ob_event_callback_reg(app_scan_event_cb);
}

/** @} */
