/* ----------------------------------------------------------------------------
 * All rights reserved.
 *
 * This software is licensed under terms that can be found in the LICENSE file
 * in the root directory of this software component.
 * If no LICENSE file comes with this software, it is provided AS-IS.
 * -------------------------------------------------------------------------- */

/**
 * @defgroup BSP BSP
 * @ingroup  DOCUMENT
 * @brief
 * @details  board driver

 * @version
 * Version 1.0
 *  - Initial release
 *
 * @{
 */

#ifndef __BOARD_EVB_H
#define __BOARD_EVB_H


/*******************************************************************************
 * INCLUDES
 */
#include "RTE_driver.h"
#include "om_device.h"
#include "om_driver.h"

#ifdef __cplusplus
extern "C"
{
#endif


/*******************************************************************************
 * MACROS
 */ 
#define LED_OFF_LEVEL       GPIO_LEVEL_HIGH

#define PAD_UART1_TXD       5
#define PAD_UART1_RXD       6

#define PAD_TEST_1          19 // 测试信号1 IO
#define PAD_TEST_2          20 // 测试信号2 IO

#define PAD_RF_RXEN         13 // RF信号监测脚
#define PAD_RF_TXEN         12 // RF信号监测脚

#define PAD_BUTTON_0        22 // 按键检测 IO
#define PAD_BUTTON_1        23 // 按键检测 IO
#define PAD_BUTTON_2        26 // 按键检测 IO
#define PAD_BUTTON_3        27 // 按键检测 IO

#define CONNECT_LAMP_NUMS				1//10 // 要连接的设备的个数
#define CONNECT_LAMP_BITMASK		0x001//0x3FF // 10 bits，连接了10个设备之后，就是b'001111111111=0x3ff

#define SCAN_CONNCET_EVT_ID		((evt_type_t)(EVT_TYPE_USR_FIRST+0)) // 用户事件的ID号，
#define MASTER_RECONNCET_EVT_ID	((evt_type_t)(EVT_TYPE_USR_FIRST+1)) // 用户事件的ID号，

#define DESIGNATE_SLAVE_ADDR	0 // 只连接所设置的从机地址的设备，其他的地址不连接

#define	TEST_RF_RATE_125K			0
#define	TEST_RF_RATE_500K			1
#define	TEST_RF_RATE_1M				2
#define	TEST_RF_RATE_2M				3

#define	TEST_RF_RATE					TEST_RF_RATE_125K

////////////////////////////////////////////////////////////////////////
#define PAD_LED_RED         18 // 红灯 IO
#define PAD_LED_GREEN       17 // 绿灯 IO
#define PAD_LED_BLUE        16 // 蓝灯 IO

////////////////////////////////////////////////////////////////////////
typedef enum{
	ms_idle = 0, // 空闲状态
	ms_connected = 1, // 连接状态
	ms_disconnected = 2, // 断开状态
	ms_scanning = 3, // 扫描状态
	ms_connecting = 4, // 连接中
	ms_ctrl = 5, // 控制状态
	ms_inavailable = 0xff, // 无效状态
}machine_status_e;

typedef enum{
	ms_master = 0, // 工作在主机模式
	ms_slave = 1, // 工作在从机模式
}machine_workmode_e;

extern volatile uint8_t machine_status; // 系统状态，用于判断系统要执行什么动作
extern volatile uint8_t machine_workmode; // 工作模式，区分是主机还是从机

extern volatile uint8_t disconnect_addr[CONNECT_LAMP_NUMS + 3][7]; // 断开连接之后，把断开连接的设备的conn_idx和地址拷贝到这里，方便回连
extern volatile uint8_t disconnect_flag; // 断开连接标志，为1表示有设备断开了，全部回连上之后清零
extern volatile uint8_t disconnect_cnt; // 断开连接设备的个数计数器
extern volatile uint8_t re_connect_cnt; // 重连计数器，如果回连上或者是连接超时，还有其他设备需要回连的就发起下一个连接，不要一直只对同一个设备回连

extern volatile uint8_t connected_addr[CONNECT_LAMP_NUMS + 3][7]; // 保存已经连接了的设备的地址，用于判断该设备是否已经被连接
extern volatile uint8_t connect_id; // 扫描到广播包里面的id号，用于发起连接

extern volatile uint16_t connected_bitmask; // 已经连接了的设备，设备对应一个bit

extern void led_set_itf(uint8_t red, uint8_t green, uint8_t blue);
extern int8_t get_devinfo_connct(void);

#ifdef __cplusplus
}
#endif


#endif  /*__BOARD_EVB_H */


/** @} */
