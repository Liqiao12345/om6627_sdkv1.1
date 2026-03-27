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
#include "omble.h"
#include "service_tspp.h"
#include "om_fifo.h"
#include "om_log.h"
#include "om_driver.h"
#include "bsp.h"
#include "evt.h"
#include "evt_timer.h"

/*********************************************************************
 * LOCAL VARIABLES
 */
// Start handle
static uint16_t m_tspp_start_handle;
static uint16_t m_trans_enabled;

/*********************************************************************
 * TYPEDEFS
 */
enum {
    IDX_TSPP_SVC,
    IDX_TSPP_CHAR1,
    IDX_TSPP_CHAR1_VAL,
    IDX_TSPP_CHAR1_VAL_DESC,
    IDX_TSPP_CHAR2,
    IDX_TSPP_CHAR2_VAL,
    IDX_TSPP_CHAR2_VAL_DESC,
    IDX_TSPP_NOTIFY_CHAR,
    IDX_TSPP_NOTIFY_VAL,
    IDX_TSPP_NOTIFY_DESC,
};

/*********************************************************************
 * LOCAL FUNCTIONS
 */
static void service_tspp_init(void)
{
    static const uint8_t serv_tspp[2]	= {0xF0, 0xFF};
    static const uint8_t tspp_char1[2]	= {0xF5, 0xFF};
    static const uint8_t tspp_char2[2]	= {0xF1, 0xFF};
    static const uint8_t tspp_notify[2]	= {0xF4, 0xFF};
    static const uint8_t tspp_ntfInd[2]	= {0xF8, 0xFF};
	
    static const ob_gatt_item_t atts_tspp[] = 
    {
        { ob_att_char_def, 	OB_UUID_16BIT, OB_ATT_PROP_READ },
        { tspp_char1,     	OB_UUID_16BIT, OB_ATT_PROP_READ | OB_ATT_PROP_NTF },
        { ob_att_cccd_def,	OB_UUID_16BIT, OB_ATT_PROP_READ | OB_ATT_PROP_WRITE },
		
        { ob_att_char_def,	OB_UUID_16BIT, OB_ATT_PROP_READ },
        { tspp_char2,		OB_UUID_16BIT, OB_ATT_PROP_READ | OB_ATT_PROP_NTF },
        { ob_att_cccd_def,	OB_UUID_16BIT, OB_ATT_PROP_READ | OB_ATT_PROP_WRITE },
		
        { ob_att_char_def, 	OB_UUID_16BIT, OB_ATT_PROP_READ },
        { tspp_notify,     	OB_UUID_16BIT, OB_ATT_PROP_NTF | OB_ATT_PROP_WRITE_CMD },
        { ob_att_cccd_def, 	OB_UUID_16BIT, OB_ATT_PROP_READ | OB_ATT_PROP_WRITE },
    };
    static const ob_gatt_serv_t att_serv_hid = 
    {
        serv_tspp, OB_UUID_16BIT,
        sizeof(atts_tspp) / sizeof(atts_tspp[0]), atts_tspp
    };
		
    ob_gatts_add_service(&att_serv_hid, &m_tspp_start_handle);
	
}

static evt_timer_t evt_timer_0;
static uint8_t tspp_send_data[5] = {0xFA, 0x00, 0xFB, 0x00, 0x50 };
static uint8_t tspp_char1_val_data[4] = {0x01, 0x02, 0x03, 0x04 };
static uint8_t tspp_char2_val_data[4] = {0xA1, 0xA2, 0xA3, 0xA4 };

static void evt_timer_0_handler(evt_timer_t *timer, void *param)
{
		static uint16_t food_temp = 250;
		static uint16_t grill_temp = 260;
		static uint8_t battery_level = 80;
	
		if(food_temp ++ > 1000)
			food_temp = 250;
		if(grill_temp ++ > 1000)
			grill_temp = 260;
		if(battery_level ++ > 100)
			battery_level = 30;
		
		memcpy(&tspp_send_data[0], (uint8_t *)&food_temp, 2);
		memcpy(&tspp_send_data[2], (uint8_t *)&grill_temp, 2);
		tspp_send_data[4] = battery_level;
		
    ob_gatts_hvx_t hvx = 
    {
        OB_HANDLE_VALUE_NTF,
        m_tspp_start_handle + IDX_TSPP_NOTIFY_VAL, // handle
        tspp_send_data,
        sizeof(tspp_send_data),
        m_tspp_start_handle,
    };
		
    ob_gatts_send_hvx(0, &hvx);
    
    om_log(OM_LOG_INFO, "TsppTx \r\n");
}

static void tspp_event_cb(uint16_t evt_id, const omble_evt_t *evt)
{
//    om_log(OM_LOG_INFO, "tspp_event_cb evtId=0x%x \r\n",evt_id );
	
    if (evt_id == OB_GATTS_EVT_READ_REQ) {
        const ob_gatts_evt_read_req_t *req = &evt->gatt.read_req;
		
        om_log(OM_LOG_INFO, "READ_REQ attHdl=0x%x \r\n",req->att_hdl);
		
        if ( req->att_hdl == m_tspp_start_handle + IDX_TSPP_CHAR1_VAL ) {
            ob_gatts_read_response(evt->gatt.conn_idx, OB_GATT_ERR_NO_ERROR, tspp_char1_val_data, sizeof(tspp_char1_val_data));
        } else if ( req->att_hdl == m_tspp_start_handle + IDX_TSPP_CHAR2_VAL ) {
            ob_gatts_read_response(evt->gatt.conn_idx, OB_GATT_ERR_NO_ERROR, tspp_char2_val_data, sizeof(tspp_char2_val_data));
        }			
    } else if (evt_id == OB_GATTS_EVT_WRITE_REQ) {
        const ob_gatts_evt_write_req_t *req = &evt->gatt.write_req;
		
        om_log(OM_LOG_INFO, "WRITE_REQ attHdl=0x%x \r\n",req->att_hdl);
		
        if (req->att_hdl == m_tspp_start_handle + IDX_TSPP_NOTIFY_DESC) {
            ob_gatts_write_response(evt->gatt.conn_idx, OB_GATT_ERR_NO_ERROR);
            m_trans_enabled = req->data[0]; 				/* 获取主机端发来的开启通知的标志 */

            if (m_trans_enabled) {
                evt_timer_set(&evt_timer_0, 3000, EVT_TIMER_REPEAT, evt_timer_0_handler, NULL);
            } else {
                evt_timer_del(&evt_timer_0);
            }
        }
    } else if (evt_id == OB_GATT_EVT_TX_COMPLETE) {
        om_log(OM_LOG_INFO, "TsppTxDone \r\n");
    } else if (evt_id == OB_GAP_EVT_CONNECTED) {
        om_log(OM_LOG_INFO, "CONNECTED \r\n");
        if(machine_workmode == ms_slave)
            machine_status = ms_connected; 
		
        led_set_itf(GPIO_LEVEL_HIGH, GPIO_LEVEL_LOW, GPIO_LEVEL_HIGH);
		
        m_trans_enabled = false;
    } else if (evt_id == OB_GAP_EVT_DISCONNECTED) {
        om_log(OM_LOG_INFO, "DISCONNECTED \r\n");
        if(machine_workmode == ms_slave)
            machine_status = ms_disconnected;
		
        m_trans_enabled = false;
    } else if (evt_id == OB_GATT_EVT_MTU_EXCHANGED) {
        om_log(OM_LOG_INFO, "MTU_EXCHANGED \r\n");
    }
}

/*******************************************************************************
 * PUBLIC FUNCTIONS
 */
void app_tspp_init(void)
{
    service_tspp_init();
    ob_event_callback_reg(tspp_event_cb);
}

/** @} */
