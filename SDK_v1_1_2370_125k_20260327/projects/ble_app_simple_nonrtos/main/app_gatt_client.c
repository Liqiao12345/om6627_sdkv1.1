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
#include "om_log.h"
#include "bsp.h"
#include "evt_timer.h"

/*******************************************************************************
 * MACROS
 */
#define printf(...) om_log(OM_LOG_INFO, ##__VA_ARGS__)

extern ob_gap_addr_t last_conn;

static evt_timer_t evt_timer_heartbeat, evt_timer_packetloss; 

/*******************************************************************************
 * LOCAL FUNCTIONS
 */
static uint16_t disc_all_service_flag, group_st_hdl, group_en_hdl, char_en_hdl, desc_st_hdl, desc_en_hdl, first_char_hdl;

static uint16_t packetloss_send_cnt = 0, packetloss_recv_cnt = 0;

static void evt_timer_heartbeat_handler(evt_timer_t *timer, void *param)
{
	uint32_t err;
	uint8_t heartbeat_data[] = {0xAB,0xCD,0xEF,0x00};

//	log_debug("evt_timer_heartbeat_handler,connected_bitmask = 0x%04x, ", connected_bitmask);
	for(uint8_t i = 0; i < CONNECT_LAMP_NUMS; i ++)
	{
		if(1 == ((connected_bitmask >> i) & 0x01))
		{
			err = ob_gattc_write(i, 0x0022, OB_GATTC_WRITE_REQ, heartbeat_data, sizeof(heartbeat_data));
//			log_debug("err_%d=%d,", i, err);
		}
	}
//	log_debug("\n");
}

static void evt_timer_packetloss_handler(evt_timer_t *timer, void *param)
{
	uint32_t err;
	uint8_t packetloss_data[] = {0xFC, 0xFF, 0x01, 0x00, 0x05, 0x00, 0x00, 0x00};
	
//	log_debug("evt_timer_packetloss_handler,connected_bitmask = 0x%04x, ", connected_bitmask);
	for(uint8_t i = 0; i < CONNECT_LAMP_NUMS; i ++)
	{
		if(1 == ((connected_bitmask >> i) & 0x01))
		{
			err = ob_gattc_write(i, 0x0022, OB_GATTC_WRITE_REQ, packetloss_data, sizeof(packetloss_data));
//			log_debug("err_%d=%d,", i, err);
		}
	}
//	log_debug("\n");
	
	packetloss_send_cnt ++;
}

/**
 *******************************************************************************
 * @brief  BLE event process callback
 * @param[in] evt_id  event id
 * @param[in] evt     event parameters
 *******************************************************************************
 */
static void app_gatt_event_cb(uint16_t evt_id, const omble_evt_t *evt)
{
    if (evt_id == OB_GAP_EVT_CONNECTED) {
        // conn_idx = evt->gap.conn_idx;
    } else if (evt_id == OB_GAP_EVT_DISCONNECTED) {
    } else if (evt_id == OB_GAP_EVT_ADV_STATE_CHANGED) {
    } else if (evt_id == OB_GATT_EVT_MTU_EXCHANGED) {
    } else if (evt_id == OB_GATTC_EVT_FIND_SERV_RSP) {
        const ob_gattc_evt_find_serv_rsp_t *rsp = &evt->gatt.find_serv_rsp;
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            for (int i = 0; i < rsp->service_num; i++) {
                log_debug("Service: 0x%04X - 0x%04X  ", rsp->service[i].start_hdl, rsp->service[i].end_hdl);
                if (rsp->service[i].uuid_len == 2) {
                    log_debug("0x%04X\n", rsp->service[i].uuid[0] + (rsp->service[i].uuid[1] << 8));
                } else {
                    log_debug_array(rsp->service[i].uuid, rsp->service[i].uuid_len);
                    log_debug("\n");
                }
            }
        } else if (rsp->status == OB_GATT_ERR_ATTRIBUTE_NOT_FOUND) {
            log_debug("No GATT service found.\n");
        }
    } else if (evt_id == OB_GATTC_EVT_FIND_SERV_BY_UUID_RSP) {
        const ob_gattc_evt_find_serv_by_uuid_rsp_t *rsp = &evt->gatt.find_serv_by_uuid_rsp;
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            for (int i = 0; i < rsp->service_num; i++) {
                log_debug("Service: 0x%04X - 0x%04X  ", rsp->service[i].start_hdl, rsp->service[i].end_hdl);
                if (rsp->service[i].uuid_len == 2) {
                    log_debug("0x%04X\n", rsp->service[i].uuid[0] + (rsp->service[i].uuid[1] << 8));
                } else {
                    log_debug_array(rsp->service[i].uuid, rsp->service[i].uuid_len);
                    log_debug("\n");
                }
            }
        } else if (rsp->status == OB_GATT_ERR_ATTRIBUTE_NOT_FOUND) {
            log_debug("No GATT service found.\n");
        }
    } else if (evt_id == OB_GATTC_EVT_FIND_CHAR_RSP) {
        const ob_gattc_evt_find_char_rsp_t *rsp = &evt->gatt.find_char_rsp;
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            for (int i = 0; i < rsp->char_num; i++) {
                log_debug("Char Value Handle: 0x%02X\n", rsp->characteristic[i].value_hdl);
                log_debug("Char UUID:  ");
                if (rsp->characteristic[i].uuid_len == 2) {
                    log_debug("0x%04X\n", rsp->characteristic[i].uuid[0] + (rsp->characteristic[i].uuid[1] << 8));
                } else {
                    log_debug_array(rsp->characteristic[i].uuid, rsp->characteristic[i].uuid_len);
                    log_debug("\n");
                }
                log_debug("Char Prop: %02X\n", rsp->characteristic[i].properties);
            }
        } else if (rsp->status == OB_GATT_ERR_ATTRIBUTE_NOT_FOUND) {
            log_debug("No GATT characteristic found.\n");
        }
    } else if (evt_id == OB_GATTC_EVT_FIND_DESC_RSP) {
        const ob_gattc_evt_find_desc_rsp_t *rsp = &evt->gatt.find_desc_rsp;
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            for (int i = 0; i < rsp->desc_num; i++) {
                log_debug("Desc Handle: 0x%02X\n", rsp->descriptor[i].att_hdl);
                log_debug("Desc UUID:  ");
                if (rsp->descriptor[i].uuid_len == 2) {
                    log_debug("0x%04X\n", rsp->descriptor[i].uuid[0] + (rsp->descriptor[i].uuid[1] << 8));
                } else {
                    log_debug_array(rsp->descriptor[i].uuid, rsp->descriptor[i].uuid_len);
                    log_debug("\n");
                }
            }
        } else if (rsp->status == OB_GATT_ERR_ATTRIBUTE_NOT_FOUND) {
            log_debug("No GATT descriptor found.\n");
        }
    } else if (evt_id == OB_GATTC_EVT_READ_RSP) {
        const ob_gattc_evt_read_rsp_t *rsp = &evt->gatt.read_rsp;
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            log_debug("GATT read by handle success: ");
            log_debug_array(rsp->data, rsp->len);
            log_debug("\n");
        } else {
            log_debug("GATT read by handle failed: 0x%02X.\n", rsp->status);
        }
    } else if (evt_id == OB_GATTC_EVT_READ_BY_UUID_RSP) {
        const ob_gattc_evt_read_by_uuid_rsp_t *rsp = &evt->gatt.read_by_uuid_rsp;
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            log_debug("GATT read by uuid success(hdl:0x%02X): ", rsp->att_hdl);
            log_debug_array(rsp->data, rsp->len);
            log_debug("\n");
        } else {
            log_debug("GATT read by uuid failed: 0x%02X.\n", rsp->status);
        }
    } else if (evt_id == OB_GATTC_EVT_HVX_IND) {
        const ob_gattc_evt_hvx_ind_t *hvx = &evt->gatt.hvx_ind;

        // 特征 0x001B 用于温度（5字节）或丢包测试回复（8字节）
        if (hvx->att_hdl == 0x001B) {
            if (hvx->len == 5) {
                // 温度数据
                uint16_t food = hvx->data[0] | (hvx->data[1] << 8);
                uint16_t grill = hvx->data[2] | (hvx->data[3] << 8);
                uint8_t battery = hvx->data[4];
                if (food == 0xFFF6) {
                    printf("No probe detected.\n");
                } else {
                    printf("Food: %d, Grill: %d, Battery: %d%%\n", food, grill, battery);
                }
            } else if (hvx->len == 8) {
								int8_t rssi = -127;
								extern uint16_t ob_gap_conn_handle_get(uint8_t conn_idx);
								extern int8_t bbc_rssi_get(uint8_t link_id);
								uint16_t conn_handle = ob_gap_conn_handle_get(evt->gap.conn_idx);
								rssi = bbc_rssi_get(conn_handle);
                packetloss_recv_cnt ++;
                // 丢包测试回复
                printf("Packet loss:");
                for (int i = 0; i < 8; i++) printf("%02X ", hvx->data[i]);
                printf(", send_cnt=%d, recv_cnt=%d, rssi=%d.\n", packetloss_send_cnt, packetloss_recv_cnt, rssi);
                // 可根据需要进一步解析，例如判断前两字节是否与发送的测试包匹配
            } else {
                printf("Unexpected notification length on 0x001B: %d\n", hvx->len);
            }
        }
        // 其他特征（如 FFF4 自身可能还有通知，但未使用）
        else if (hvx->att_hdl == 0x0022) {
            // 如果将来 FFF4 直接发送通知，可在此处理
            printf("FFF4 notification: len=%d, data: ", hvx->len);
            for (int i=0; i<hvx->len; i++) printf("%02X ", hvx->data[i]);
            printf("\n");
				}
		} else {
    }
}


#define DUMP(d, l) do { for(int i=0;i<l;i++) printf("%02X ", d[i]); printf("\n"); } while(0)
static uint16_t disc_all_service_flag, group_st_hdl, group_en_hdl, char_en_hdl, desc_st_hdl, desc_en_hdl;
static uint32_t app_gatt_client_disc_all_service(uint8_t conn_idx, uint16_t start_hdl, uint16_t end_hdl, uint8_t state)
{
    // ob_gattc_mtu_req(conn_idx);
    disc_all_service_flag = true;
    return ob_gattc_find_service_by_handle(conn_idx, 0x0001, 0xFFFF);
}
static char *get_uuid_str(uint16_t uuid)
{
    const static struct uuid_str_t {
        int num;
        char *str;
    } uuid_str[] = {
        { 0x1800, "Generic Access" },
        { 0x1801, "Generic Attribute" },
        { 0x1804, "Tx Power" },
        { 0x1805, "Current Time" },
        { 0x1808, "Glucose" },
        { 0x1809, "Health Thermometer" },
        { 0x180A, "Device Information" },
        { 0x180D, "Heart Rate" },
        { 0x180F, "Battery" },
        { 0x1810, "Blood Pressure" },
        { 0x1811, "Alert Notification" },
        { 0x1812, "Human Interface Device" },
        { 0x1813, "Scan Parameters" },
        { 0x1827, "Mesh Provisioning" },
        { 0x1828, "Mesh Proxy" },
        { 0x2A00, "Device Name" },
        { 0x2A01, "Appearance" },
        { 0x2A02, "Peripheral Privacy Flag" },
        { 0x2A03, "Reconnection Address" },
        { 0x2A04, "Peripheral Preferred Connection Parameters" },
        { 0x2A05, "Service Changed" },
        { 0x2A07, "Tx Power Level" },
        { 0x2A08, "Date Time" },
        { 0x2A09, "Day of Week" },
        { 0x2A0A, "Day Date Time" },
        { 0x2A0C, "Exact Time 256" },
        { 0x2A0E, "Time Zone" },
        { 0x2A0F, "Local Time Information" },
        { 0x2A18, "Glucose Measurement" },
        { 0x2A19, "Battery Level" },
        { 0x2A21, "Measurement Interval" },
        { 0x2A22, "Boot Keyboard Input Report" },
        { 0x2A23, "System ID" },
        { 0x2A24, "Model Number String" },
        { 0x2A25, "Serial Number String" },
        { 0x2A26, "Firmware Revision String" },
        { 0x2A27, "Hardware Revision String" },
        { 0x2A28, "Software Revision String" },
        { 0x2A29, "Manufacturer Name String" },
        { 0x2A2A, "IEEE 11073-20601 Regulatory Certification Data List" },
        { 0x2A2B, "Current Time" },
        { 0x2A32, "Boot Keyboard Output Report" },
        { 0x2A33, "Boot Mouse Input Report" },
        { 0x2A34, "Glucose Measurement Context" },
        { 0x2A35, "Blood Pressure Measurement" },
        { 0x2A37, "Heart Rate Measurement" },
        { 0x2A38, "Body Sensor Location" },
        { 0x2A39, "Heart Rate Control Point" },
        { 0x2A3F, "Alert Status" },
        { 0x2A4A, "HID Information" },
        { 0x2A4B, "Report Map" },
        { 0x2A4C, "HID Control Point" },
        { 0x2A4D, "Report" },
        { 0x2A4E, "Protocol Mode" },
        { 0x2A4F, "Scan Interval Window" },
        { 0x2A50, "PnP ID" },
        { 0x2A51, "Glucose Feature" },
        { 0x2A6D, "Pressure" },
        { 0x2A6E, "Temperature" },
        { 0x2A6F, "Humidity" },
        { 0x2AA6, "Central Address Resolution" },
        { 0x2AA7, "CGM Measurement" },
        { 0x2AA8, "CGM Feature" },
        { 0x2AA9, "CGM Status" },
        { 0x2AAA, "CGM Session Start Time" },
        { 0x2AAB, "CGM Session Run Time" },
        { 0x2AAC, "CGM Specific Ops Control Point" },
        { 0x2ADB, "Mesh Provisioning Data In" },
        { 0X2ADC, "Mesh Provisioning Data Out" },
        { 0X2ADD, "Mesh Proxy Data In" },
        { 0X2ADE, "Mesh Proxy Data Out" },
        { 0x2800, "Primary Service" },
        { 0x2801, "Secondary Service" },
        { 0x2802, "Include" },
        { 0x2803, "Characteristic" },
        { 0x2900, "Characteristic Extended Properties" },
        { 0x2901, "Characteristic User Description" },
        { 0x2902, "Client Characteristic Configuration" },
        { 0x2903, "Server Characteristic Configuration" },
        { 0x2904, "Characteristic Presentation Format" },
        { 0x2905, "Characteristic Aggregate Format" },
        { 0x2906, "Valid Range" },
        { 0x2907, "External Report Reference" },
        { 0x2908, "Report Reference" },
        { 0xFEBA, "Tencent Holdings Limited" },
        { 0xFEB2, "Microsoft Corporation" },
        { 0xFE95, "Xiaomi Inc." },
        { 0xFE59, "Nordic Semiconductor ASA" },
        { 0xFDAB, "Xiaomi Inc." },
        { 0xFDAA, "Xiaomi Inc." },
    };
    for (size_t i = 0; i < sizeof(uuid_str) / sizeof(uuid_str[0]); i++) {
        if (uuid == uuid_str[i].num) {
            return uuid_str[i].str;
        }
    }
    return "-";
}

static void dump_service(const ob_gatt_service_t *serv)
{
    printf("[0x%04X - 0x%04X] UUID: ", serv->start_hdl, serv->end_hdl);
    if (serv->uuid_len == 2) {
        uint16_t uuid = serv->uuid[0] + (serv->uuid[1] << 8);
        printf("0x%04X | %s\n", uuid, get_uuid_str(uuid));

    } else {
        DUMP(serv->uuid, serv->uuid_len);
    }
}

static void dump_character(int conn_idx, const ob_gatt_characteristic_t *character)
{
    printf("[0x%04X]     CHAR UUID: ", character->value_hdl - 1);
    if (character->uuid_len == 2) {
        uint16_t uuid = character->uuid[0] + (character->uuid[1] << 8);
        printf("0x%04X | %s\n", uuid, get_uuid_str(uuid));
    } else {
        DUMP(character->uuid, character->uuid_len);
    }
    printf("[0x%04X]          PROP:   0x%02X | ", character->value_hdl, character->properties);
    char prop[64] = { '\0' };
    strcat(prop, (character->properties & OB_ATT_PROP_IND) == OB_ATT_PROP_IND ? "IND " : "");
    strcat(prop, (character->properties & OB_ATT_PROP_NTF) == OB_ATT_PROP_NTF ? "NTF " : "");
    strcat(prop, (character->properties & OB_ATT_PROP_WRITE) == OB_ATT_PROP_WRITE ? "WRITE_REQ " : "");
    strcat(prop, (character->properties & OB_ATT_PROP_WRITE_CMD) == OB_ATT_PROP_WRITE_CMD ? "WRITE_CMD " : "");
    strcat(prop, (character->properties & OB_ATT_PROP_READ) == OB_ATT_PROP_READ ? "READ " : "");
    printf("%s", prop);
    // 注释掉自动读取
    // if ((character->properties & OB_ATT_PROP_READ) == OB_ATT_PROP_READ) {
    //     ob_gattc_read(conn_idx, character->value_hdl, 0);
    // } else {
    //     printf("\n");
    // }
    printf("\n");  // 直接换行
}

static void dump_descriptor(const ob_gatt_descriptor_t *desc)
{
    printf("[0x%04X]          DESC: ", desc->att_hdl);
    if (desc->uuid_len == 2) {
        uint16_t uuid = desc->uuid[0] + (desc->uuid[1] << 8);
        printf("0x%04X | %s\n", uuid, get_uuid_str(uuid));
    } else {
        DUMP(desc->uuid, desc->uuid_len);
    }
}
void dump_read_data(const ob_gattc_evt_read_rsp_t *rsp)
{
    if (rsp->status == 0) {
        int dump_len = rsp->len <= 20 ? rsp->len : 20, string_flag = 1;
        for (int i = 0; i < dump_len; i++) {
            if ((rsp->data[i] < ' ' || rsp->data[i] > '~') && !(i == dump_len - 1 && rsp->data[i] == '\0')) {
                string_flag = 0;
                break;
            }
        }
        char *suffix = dump_len == 20 ? "..." : "";
        if (dump_len >= 3 && string_flag) {
            char output[21] = { '\0' };
            strncpy(output, (char *)rsp->data, dump_len);
            printf(" | \"%s\"%s\n", output, suffix);
        } else {
            printf(" | { ");
            for (int i = 0; i < dump_len; i++) {
                printf("%02X ", rsp->data[i]);
            }
            printf( "%s}\n", suffix);
        }
    } else if ((rsp->status & 0xFF) == 0x05) {
        printf("| { Read Insufficient Authentication }\n");
    } else {
        printf("| { Read Failed 0x%02X }\n", rsp->status & 0xFF);
    }
}

void connect_manerge(const omble_evt_t *evt)
{
    uint8_t cpy_flag = 0; // 断开连接的设备地址，如果被回连了，那么断开连接数据里面保存的地址信息要往前挪动，填补回连了的空间
      
    // 连接参数更新
    ob_gap_conn_params_t param = {90 /*90 * 1.25 = 112.5ms*/, 2, 500 /*500 * 10 = 5S*/};
    ob_gap_conn_param_update(evt->gap.conn_idx, &param);
			
    // 启用 FFF4 的通知（句柄 0x0023）
    uint16_t cccd_handle_fff4 = 0x0023;
    uint16_t enable_val = 0x0001;
    ob_gattc_write(evt->gatt.conn_idx, cccd_handle_fff4, OB_GATTC_WRITE_REQ, (uint8_t*)&enable_val, 2);

    // 启用通知（特征 0xFFF5 的 CCCD 句柄 0x001C）
    uint16_t cccd_handle_fff5 = 0x001C;
    ob_gattc_write(evt->gatt.conn_idx, cccd_handle_fff5, OB_GATTC_WRITE_REQ, (uint8_t*)&enable_val, 2);

    evt_timer_set(&evt_timer_heartbeat, 20 * 1000, EVT_TIMER_REPEAT, evt_timer_heartbeat_handler, NULL); // 设置20s软定时器
    evt_timer_set(&evt_timer_packetloss, 1000, EVT_TIMER_REPEAT, evt_timer_packetloss_handler, NULL); // 设置1000ms软定时器

    connected_bitmask |= (0x01 << evt->gap.conn_idx); // 对应的bit置1

    if(machine_status != ms_ctrl) { // 如果不是控制状态
        for(uint8_t i = 0; i < CONNECT_LAMP_NUMS; i ++) { // 循环查找，看这个地址的设备是否已经被连上了
            if(0 == memcmp((uint8_t *)&connected_addr[i][0], &last_conn, 7)) { // 对比地址，看是否连接过，如果连接过则直接返回
                memset((uint8_t *)&connected_addr[i][0], 0x00, 7); // 可能会存在多个同样的地址，页就是被多次连接过，所以需要清理掉
            }
        }

        memcpy((uint8_t *)&connected_addr[evt->gap.conn_idx][0], &last_conn, 7); // 保存连接上的设备地址

        if(connected_bitmask != CONNECT_LAMP_BITMASK) { // 如果还没有达到最大连接个数
            machine_status = ms_scanning; // 设为扫描状态
            evt_set(SCAN_CONNCET_EVT_ID); // 发事件重新开始扫描
        } else if(connected_bitmask == CONNECT_LAMP_BITMASK) { // 如果等于最大连接个数
            machine_status = ms_ctrl; // 状态就更改成控制数据的状态
						
            led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_LOW, GPIO_LEVEL_HIGH);

            log_debug("connect all slave ok,,connected_bitmask = 0x%04x\n", connected_bitmask);
        }
				
        return; // 直接返回
    }

    memcpy((uint8_t *)&connected_addr[evt->gap.conn_idx][0], &last_conn, 7); // 如果是这个地址没有被连接过，则拷贝地址保存起来，方便写词比对判断
		
    cpy_flag = 0; // 断开连接地址数据里面的数据是否需要挪动
    for(uint8_t i = 0; i < CONNECT_LAMP_NUMS; i ++) {
        if(cpy_flag == 0) {
            if(0 == memcmp((uint8_t *)&disconnect_addr[i][0], &last_conn, 7)) { // 如果断开连接地址数组里面找到这个地址，那么要把后面的数据往前挪动一下
                cpy_flag = 1; // 需要把后面的数据往前挪动

                if(disconnect_cnt > 0) // 如果断开连接的个数不为0
                    disconnect_cnt --;
            }
        }
						
        if((cpy_flag == 1) && (disconnect_cnt > 0)) {
            memcpy((uint8_t *)&disconnect_addr[i][0], (uint8_t *)&disconnect_addr[i + 1][0], 7); // 往前挪动

            if(i >= CONNECT_LAMP_NUMS - 1) { // 注意最后一个，不要越界了
                memset((uint8_t *)&disconnect_addr[i + 1][0], 0x00, 7); // 最后一个清零
                break;
            }
        }
    }
		
    log_debug("conn_idx=%d,type=%d,connected_addr=%02X:%02X:%02X:%02X:%02X:%02X\n", 
                evt->gap.conn_idx, connected_addr[evt->gap.conn_idx][0],
                connected_addr[evt->gap.conn_idx][6],connected_addr[evt->gap.conn_idx][5],
                connected_addr[evt->gap.conn_idx][4],connected_addr[evt->gap.conn_idx][3],
                connected_addr[evt->gap.conn_idx][2],connected_addr[evt->gap.conn_idx][1]);
	
    log_debug("disconnected_addr=%02X:%02X:%02X:%02X:%02X:%02X,disconnect_cnt=%d\n", 
                disconnect_addr[evt->gap.conn_idx][6],disconnect_addr[evt->gap.conn_idx][5],
                disconnect_addr[evt->gap.conn_idx][4],disconnect_addr[evt->gap.conn_idx][3],
                disconnect_addr[evt->gap.conn_idx][2],disconnect_addr[evt->gap.conn_idx][1],
                disconnect_cnt);
				
    if(machine_status == ms_ctrl) {
        if(disconnect_cnt > 0)
            evt_set(MASTER_RECONNCET_EVT_ID); // 设置重连事件
    }
}

static void app_gatt_client_disc_all_event_cb(uint16_t evt_id, const omble_evt_t *evt)
{
    if (!disc_all_service_flag) {
        return;
    }
    if (evt_id == OB_GATTC_EVT_FIND_SERV_RSP) {
        const ob_gattc_evt_find_serv_rsp_t *rsp = &evt->gatt.find_serv_rsp;
    
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            group_st_hdl = rsp->service[0].start_hdl;
            group_en_hdl = rsp->service[0].end_hdl;
            first_char_hdl = 0;
            dump_service(&rsp->service[0]);
            // 特征从服务起始句柄+1开始，跳过服务声明
            ob_gattc_find_characteristic(evt->gatt.conn_idx, group_st_hdl + 1, group_en_hdl);
        } else { // if (rsp->status == OB_GATT_ERR_ATTRIBUTE_NOT_FOUND) {
            printf("OB_GATTC_EVT_FIND_SERV_RSP,Done...\n");
            disc_all_service_flag = false;
            // 连接管理代码
            connect_manerge(evt);
        }
    } else if (evt_id == OB_GATTC_EVT_FIND_CHAR_RSP) {
        const ob_gattc_evt_find_char_rsp_t *rsp = &evt->gatt.find_char_rsp;
        
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            // 处理所有特征
            for (int i = 0; i < rsp->char_num; i++) {
                dump_character(evt->gatt.conn_idx, &rsp->characteristic[i]);
                char_en_hdl = rsp->characteristic[i].value_hdl;
                if (first_char_hdl == 0) {
                    first_char_hdl = rsp->characteristic[i].value_hdl;
                }
            }

            // 继续查找后续特征
            if (char_en_hdl < group_en_hdl) {
                ob_gattc_find_characteristic(evt->gatt.conn_idx, char_en_hdl + 1, group_en_hdl);
            } else {
                // 所有特征处理完，开始查找描述符
                desc_st_hdl = first_char_hdl + 1;
                desc_en_hdl = group_en_hdl;
                ob_gattc_find_descriptor(evt->gatt.conn_idx, desc_st_hdl, desc_en_hdl);
            }
        } else if (rsp->status == OB_GATT_ERR_ATTRIBUTE_NOT_FOUND) {
            // 没有更多特征，直接查找所有描述符
            if (first_char_hdl != 0) {
                desc_st_hdl = first_char_hdl + 1;
                desc_en_hdl = group_en_hdl;
                ob_gattc_find_descriptor(evt->gatt.conn_idx, desc_st_hdl, desc_en_hdl);
            } else {
                // 服务无特征，直接进入下一个服务
                uint16_t next_start = group_en_hdl + 1;
                if (next_start <= 0xFFFF) {
                    ob_gattc_find_service_by_handle(evt->gap.conn_idx, next_start, 0xFFFF);
                } else {
                    printf("OB_GATTC_EVT_FIND_CHAR_RSP,Done...\n");
                    disc_all_service_flag = false;
									
                    // 连接管理代码
                    connect_manerge(evt);
                }
            }
        }
    } else if (evt_id == OB_GATTC_EVT_FIND_DESC_RSP) {
        const ob_gattc_evt_find_desc_rsp_t *rsp = &evt->gatt.find_desc_rsp;
        if (rsp->status == OB_GATT_ERR_NO_ERROR) {
            // 处理所有描述符
            for (int i = 0; i < rsp->desc_num; i++) {
                dump_descriptor(&rsp->descriptor[i]);
            }
            // 继续查找剩余描述符
            uint16_t last_desc_hdl = rsp->descriptor[rsp->desc_num - 1].att_hdl;
            
            if (last_desc_hdl < desc_en_hdl) {
                desc_st_hdl = last_desc_hdl + 1;			
                ob_gattc_find_descriptor(evt->gatt.conn_idx, desc_st_hdl, desc_en_hdl);
            } else {
                // 当前服务描述符查找完毕，进入下一个服务
                uint16_t next_start = group_en_hdl + 1;
                if (next_start <= 0xFFFF) {
                    ob_gattc_find_service_by_handle(evt->gatt.conn_idx, next_start, 0xFFFF);
                } else {
                    // 已超出句柄范围，直接结束
                    printf("OB_GATTC_EVT_FIND_DESC_RSP,Done...\n");
                    disc_all_service_flag = false;
									
                    // 执行连接管理代码（可复用之前的结束代码）
                    connect_manerge(evt);
                }
            }
        } else if (rsp->status == OB_GATT_ERR_ATTRIBUTE_NOT_FOUND) {
            // 当前服务没有（更多）描述符，直接进入下一个服务
            ob_gattc_find_service_by_handle(evt->gatt.conn_idx, group_en_hdl + 1, 0xFFFF);
        }
    } else if (evt_id == OB_GATTC_EVT_READ_RSP) {
        const ob_gattc_evt_read_rsp_t *rsp = &evt->gatt.read_rsp;
        dump_read_data(rsp);
    } else if (evt_id == OB_GATT_EVT_MTU_EXCHANGED) {
        // att_mtu = evt->gatt.mtu_exchanged.mtu;
    }
    ob_event_abort();
}

/*******************************************************************************
 * PUBLIC FUNCTIONS
 */
uint32_t app_gatt_discover_service(uint8_t conn_idx, uint16_t start_handle, uint16_t end_handle)
{
    return ob_gattc_find_service_by_handle(conn_idx, start_handle, end_handle);
}

uint32_t app_gatt_discover_service_uuid(uint8_t conn_idx, const uint8_t *uuid, uint16_t uuid_len)
{
    return ob_gattc_find_service_by_uuid(conn_idx, 0x0001, 0xFFFF, uuid, uuid_len);
}

uint32_t app_gatt_discover_char(uint8_t conn_idx, uint16_t start_handle, uint16_t end_handle)
{
    return ob_gattc_find_characteristic(conn_idx, start_handle, end_handle);
}

uint32_t app_gatt_discover_desc(uint8_t conn_idx, uint16_t start_handle, uint16_t end_handle)
{
    return ob_gattc_find_descriptor(conn_idx, start_handle, end_handle);
}

uint32_t app_gatt_read(uint8_t conn_idx, uint16_t handle)
{
    return ob_gattc_read(conn_idx, handle, 0);
}

uint32_t app_gatt_read_uuid(uint8_t conn_idx, const uint8_t *uuid, uint16_t uuid_len)
{
    return ob_gattc_read_by_uuid(conn_idx, 1, 0xFFFF, uuid, uuid_len);
}

uint32_t app_gatt_write(uint8_t conn_idx, uint16_t handle,  uint8_t type, const uint8_t *data, uint16_t len)
{
    return ob_gattc_write(conn_idx, handle, type, data, len);
}

uint32_t app_gatt_client_discover_all(uint8_t conn_idx)
{
    return app_gatt_client_disc_all_service(conn_idx, 0x0001, 0xFFFF, 0);
}

void app_gatt_client_init(void)
{
    ob_event_callback_reg(app_gatt_client_disc_all_event_cb);
    ob_event_callback_reg(app_gatt_event_cb);
}


/** @} */
