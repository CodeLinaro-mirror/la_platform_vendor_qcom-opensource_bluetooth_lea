/******************************************************************************
 *  Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 *
 *  Redistribution and use in source and binary forms, with or without
 *  modification, are permitted provided that the following conditions are
 *  met:
 *      * Redistributions of source code must retain the above copyright
 *        notice, this list of conditions and the following disclaimer.
 *      * Redistributions in binary form must reproduce the above
 *        copyright notice, this list of conditions and the following
 *        disclaimer in the documentation and/or other materials provided
 *        with the distribution.
 *      * Neither the name of The Linux Foundation nor the names of its
 *        contributors may be used to endorse or promote products derived
 *        from this software without specific prior written permission.
 *
 *  THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
 *  WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 *  MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
 *  ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
 *  BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 *  CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 *  SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 *  BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 *  WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 *  OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 *  IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 *****************************************************************************/

#ifndef BTA_MCP_API_H
#define BTA_MCP_API_H

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <hardware/bt_mcp.h>
#include "bta_gatt_api.h"

using bluetooth::Uuid;
using bluetooth::mcp_server::McpServerCallbacks;


#define MAX_PLAYER_NAME_SIZE    255
#define MAX_TRACK_TITLE_SIZE    255
#define MAX_RESPONSE_DATA_LEN   255
#define MAX_MCP_CONNECTION      5

/* Media Control Point Opcodes Supported characteristics bit values */
#define MCP_MEDIA_CONTROL_PLAY               1<<0
#define MCP_MEDIA_CONTROL_PAUSE              1<<1
#define MCP_MEDIA_CONTROL_FAST_REWIND        1<<2
#define MCP_MEDIA_CONTROL_FAST_FORWARD       1<<3
#define MCP_MEDIA_CONTROL_STOP               1<<4
#define MCP_MEDIA_CONTROL_MOVE_RELATIVE      1<<5
#define MCP_MEDIA_CONTROL_PREVIOUS_SEGMENT   1<<6
#define MCP_MEDIA_CONTROL_NEXT_SEGMENT       1<<7
#define MCP_MEDIA_CONTROL_FIRST_SEGMENT      1<<8
#define MCP_MEDIA_CONTROL_LAST_SEGMENT       1<<9
#define MCP_MEDIA_CONTROL_GOTO_SEGMENT       1<<10
#define MCP_MEDIA_CONTROL_PREVIOUS_TRACK     1<<11
#define MCP_MEDIA_CONTROL_NEXT_TRACK         1<<12
#define MCP_MEDIA_CONTROL_FIRST_TRACK        1<<13
#define MCP_MEDIA_CONTROL_LAST_TRACK         1<<14
#define MCP_MEDIA_CONTROL_GOTO_TRACK         1<<15
#define MCP_MEDIA_CONTROL_PREVIOUS_GROUP     1<<16
#define MCP_MEDIA_CONTROL_NEXT_GROUP         1<<17
#define MCP_MEDIA_CONTROL_FIRST_GROUP        1<<18
#define MCP_MEDIA_CONTROL_LAST_GROUP         1<<19
#define MCP_MEDIA_CONTROL_GOTO_GROUP         1<<20

/* Playing Order Supported characteristic bit values */
#define MCP_PLAYING_OREDR_SINGLE_ONCE        1<<0
#define MCP_PLAYING_OREDR_SINGLE_REPEAT      1<<1
#define MCP_PLAYING_OREDR_IN_ORDER_ONCE      1<<2
#define MCP_PLAYING_OREDR_IN_ORDER_REPEAT    1<<3
#define MCP_PLAYING_OREDR_OLDEST_ONCE        1<<4
#define MCP_PLAYING_OREDR_OLDEST_REPEAT      1<<5
#define MCP_PLAYING_OREDR_NEWEST_ONCE        1<<6
#define MCP_PLAYING_OREDR_NEWEST_REPEAT      1<<7
#define MCP_PLAYING_OREDR_SHUFFLE_ONCE       1<<8
#define MCP_PLAYING_OREDR_SHUFFLE_REPEAT     1<<9

typedef enum {
  // TO-DO: Naming in such a way to distinguish BTIF and lower layer events
  MCP_NONE_EVENT = 70,
  MCP_INIT_EVENT,
  MCP_CLEANUP_EVENT,
  MCP_MEDIA_STATE_UPDATE,
  MCP_MEDIA_PLAYER_NAME_UPDATE,
  MCP_MEDIA_SUPPORTED_OPCODE_UPDATE,
  MCP_PLAYING_ORDER_SUPPORTED_UPDATE,
  MCP_PLAYING_ORDER_UPDATE,
  MCP_TRACK_CHANGED_UPDATE,
  MCP_TRACK_POSITION_UPDATE,
  MCP_TRACK_DURATION_UPDATE,
  MCP_TRACK_TITLE_UPDATE,
  MCP_CCID_UPDATE,
  MCP_ACTIVE_DEVICE_UPDATE,

  //local event to handle in mcp state machine
  MCP_NOTIFY_ALL,
  MCP_WRITE_RSP,
  MCP_READ_RSP,
  MCP_DESCRIPTOR_WRITE_RSP,
  MCP_DESCRIPTOR_READ_RSP,
  MCP_CONNECTION,
  MCP_DISCONNECTION,
  MCP_CONNECTION_UPDATE,
  MCP_CONGESTION_UPDATE,
  MCP_PHY_UPDATE,
  MCP_MTU_UPDATE,
  MCP_SET_ACTIVE_DEVICE,
  MCP_CONNECTION_CLOSE_EVENT,
  MCP_BOND_STATE_CHANGE_EVENT,
//media write op code event
  MCP_MEDIA_CONTROL_PLAY_REQ,
  MCP_MEDIA_CONTROL_PAUSE_REQ,
  MCP_MEDIA_CONTROL_FAST_FORWARD_REQ,
  MCP_MEDIA_CONTROL_FAST_REWIND_REQ,
  MCP_MEDIA_CONTROL_MOVE_RELATIVE_REQ,
  MCP_MEDIA_CONTROL_STOP_REQ,
  MCP_MEDIA_CONTROL_NEXT_TRACK_REQ,
  MCP_MEDIA_CONTROL_PREVIOUS_TRACK_REQ,
  MCP_PLAYING_OREDR_SHUFFLE_REPEAT_REQ,

}mcp_event_t;

//state handler declaration
typedef bool (*mcp_handler)(uint32_t event, void* param, uint8_t state);
// To-Do: To replace with correct UUID values once spec defines it
#if 0
Uuid MCS_UUID = Uuid::FromString("00008fd1-0000-1000-8000-00805F9B34FB");
Uuid GMCS_MEDIA_STATE_UUID = Uuid::FromString("00008fba-0000-1000-8000-00805F9B34FB");
Uuid GMCS_MEDIA_CONTROL_POINT_OPCODE_SUPPORTED = Uuid::FromString("00008fbc-0000-1000-8000-00805F9B34FB");
Uuid GMCS_MEDIA_PLAYER_NAME_UUID = Uuid::FromString("00008fb9-0000-1000-8000-00805F9B34FB");
Uuid GMCS_MEDIA_CONTROL_POINT = Uuid::FromString("00008fbb-0000-1000-8000-00805F9B34FB");
Uuid GMCS_TRACK_CHANGED = Uuid::FromString("00008fb1-0000-1000-8000-00805F9B34FB");
Uuid GMCS_TRACK_TITLE = Uuid::FromString("00008fb2-0000-1000-8000-00805F9B34FB");
Uuid GMCS_TRACK_DURATION = Uuid::FromString("00008fb3-0000-1000-8000-00805F9B34FB");
Uuid GMCS_TRACK_POSITION = Uuid::FromString("00008fb4-0000-1000-8000-00805F9B34FB");
Uuid GMCS_PLAYING_ORDER_SUPPORTED = Uuid::FromString("00008fb5-0000-1000-8000-00805F9B34FB");
Uuid GMCS_PLAYING_ORDER = Uuid::FromString("00008fb6-0000-1000-8000-00805F9B34FB");
Uuid GMCS_CONTENT_CONTROLID = Uuid::FromString("00008fb7-0000-1000-8000-00805F9B34FB");
Uuid DESCRIPTOR_UUID = Uuid::FromString("00002902-0000-1000-8000-00805f9b34fb");
#endif
typedef enum {
  //media conrol point success or error code
  MCP_STATUS_SUCCESS = 1,
  MCP_OPCODE_NOT_SUPPORTED,
  MCP_OPCODE_UNSUCCESSFUL,
  MCP_MEDIA_PLAYER_INACTIVE,
  MCP_COMMAND_CANNOT_COMPLETED
}mcp_error_t;

typedef enum {
  MCP_DISCONNECTED = 0x00,
  MCP_CONNECTED,
  MCP_MAX_DEVICE_STATE
} remote_device_state_t;

typedef enum {
  MCP_STATE_INACTIVE = 0x00,
  MCP_STATE_PLAYING,
  MCP_STATE_PAUSE,
  MCP_STATE_SEEKING,
  MCP_MAX_MEDIA_STATE
} mcp_state_t;

typedef struct {
  uint8_t media_state;
  uint32_t media_ctrl_point;
  uint8_t media_supported_feature;
  uint8_t player_name[MAX_PLAYER_NAME_SIZE];
  uint8_t track_changed;
  uint32_t duration;
  uint32_t position;
  uint16_t playing_order_supported;
  uint32_t playing_order_value;
  uint8_t title[MAX_TRACK_TITLE_SIZE];
  uint32_t ccid;
  mcp_handler MediaStateHandlerPointer[MCP_MAX_MEDIA_STATE];
} MediaPlayerInfo_t;

typedef struct {
  int server_if;
  Uuid mcs_service_uuid;
  Uuid media_state_uuid;
  Uuid media_player_name_uuid;
  Uuid media_control_point_uuid;
  Uuid media_control_point_opcode_supported_uuid;
  Uuid track_changed_uuid;
  Uuid track_title_uuid;
  Uuid track_duration_uuid;
  Uuid track_position_uuid;
  Uuid playing_order_supported_uuid;
  Uuid playing_order_uuid;
  Uuid ccid_uuid;
  //handle for characteristics
  uint16_t media_state_handle;
  uint16_t media_player_name_handle;
  uint16_t media_control_point_opcode_supported_handle;
  uint16_t media_control_point_handle;
  uint16_t track_changed_handle;
  uint16_t track_title_handle;
  uint16_t track_duration_handle;
  uint16_t track_position_handle;
  uint16_t playing_order_supported_handle;
  uint16_t playing_order_handle;
  uint16_t ccid_handle;
  uint16_t media_state_desc;
  uint16_t media_player_name_desc;
  uint16_t media_control_point_opcode_supported_desc;
  uint16_t media_control_point_desc;
  uint16_t track_changed_desc;
  uint16_t track_title_desc;
  uint16_t track_duration_desc;
  uint16_t track_position_desc;
  uint16_t playing_order_supported_desc;
  uint16_t playing_order_desc;
  uint16_t ccid_desc;
}mcsServerServiceInfo_t;

typedef struct {
  remote_device_state_t state;
  uint16_t media_state_notify;
  uint16_t media_player_name_notify;
  uint16_t media_control_point_notify;
  uint16_t media_control_point_opcode_supported_notify;
  uint16_t track_changed_notify;
  uint16_t track_duration_notify;
  uint16_t track_title_notify;
  uint16_t track_position_notify;
  uint16_t playing_order_notify;
  bool congested;
  int conn_id;
  int trans_id;
  int timeout;
  int latency;
  int interval;
  int rx_phy;
  int tx_phy;
  int mtu;
  RawAddress peer_bda;
  mcp_handler DeviceStateHandlerPointer[MCP_MAX_DEVICE_STATE];
}RemoteDevice;

typedef struct {
  std::vector<RawAddress> address;
  int set_id;
}ActiveDevice;

typedef struct {
  uint8_t status;
  uint16_t notification;
  uint32_t trans_id;
  uint32_t desc_handle;
  uint32_t char_handle;
  bool need_rsp;
  bool prep_rsp;

  //is to send notification
  std::vector<uint8_t> value;
}tMCP_DESC_WRITE;

typedef struct {
  uint8_t status;
  uint32_t trans_id;
  uint32_t desc_handle;
  uint32_t char_handle;
}tMCP_DESC_READ;

typedef struct {
  uint8_t status;
  uint32_t trans_id;
  uint32_t char_handle;
}tMCP_READ;

typedef struct {
  uint8_t status;
  bool need_rsp;
  bool prep_rsp;
  uint16_t offset;
  uint16_t trans_id;
  uint32_t char_handle;
  //is to send notification
  int data;
}tMCP_WRITE;

typedef struct {
  uint8_t status;
  RemoteDevice remoteDevice;
}tMCP_CONNECTION;

typedef struct {
  uint8_t status;
  RemoteDevice *remoteDevice;
}tMCP_CONN_UPDATE;

typedef struct {
  uint8_t status;
  RemoteDevice *remoteDevice;
}tMCP_DISCONNECTION;

typedef struct {
  bool congested;
  RemoteDevice *remoteDevice;
} tMCP_CONGESTION;

typedef struct {
  uint8_t status;
  uint8_t tx_phy;
  uint8_t rx_phy;
  RemoteDevice *remoteDevice;
} tMCP_PHY;

typedef struct {
  uint8_t status;
  uint16_t mtu;
  RemoteDevice *remoteDevice;
} tMCP_MTU;

typedef struct {
  uint8_t state;
}tMCP_MEDIA_STATE;

typedef struct {
  uint32_t operation;
}tMCP_MEDIA_CONTROL_POINT;

typedef struct {
  uint32_t supported;
}tMCP_MEDIA_OPCODE_SUPPORT;

typedef struct {
  uint8_t *name;
  uint16_t len;
}tMCP_MEDIA_PLAYER_NAME;

typedef struct {
  bool status;
}tMCP_TRACK_CHANGED;

typedef struct {
  int32_t position;
}tMCP_TRACK_POSTION;

typedef struct {
  uint8_t duration;
}tMCP_TRACK_DURATION;

typedef struct {
  uint8_t *title;
  uint16_t len;
}tMCP_TRACK_TITLE;

typedef struct {
  uint32_t ccid;
}tMCP_CONTENT_CONTROL_ID;

typedef struct {
  RawAddress addr;
}tMCP_CONNECTION_CLOSE;

typedef struct {
  RawAddress addr;
  int state;
}tMCP_BOND_STATE_CHANGE;

typedef struct {
  uint32_t order_supported;
}tMCP_PLAYING_ORDER_SUPPORT;

typedef struct {
  uint32_t order;
}tMCP_PLAYING_ORDER;

typedef struct {
  RawAddress address;
  uint16_t set_id;
}tMCP_SET_ACTIVE_DEVICE;

typedef struct {
  std::vector<uint8_t> data;
}tMCP_MEDIA_UPDATE;

union tMCP_MEDIA_OPERATION{
  tMCP_MEDIA_UPDATE MediaUpdateOp;
  tMCP_SET_ACTIVE_DEVICE SetActiveDeviceOp;
  tMCP_DESC_WRITE WriteDescOp;
  tMCP_DESC_READ ReadDescOp;
  tMCP_WRITE WriteOp;
  tMCP_READ ReadOp;
  tMCP_CONNECTION ConnectionOp;
  tMCP_CONN_UPDATE ConnectionUpdateOp;
  tMCP_DISCONNECTION DisconnectionOp;
  tMCP_CONGESTION CongestionOp;
  tMCP_MTU MtuOp;
  tMCP_PHY PhyOp;
};

typedef union tMCP_MEDIA_OPERATION tMCP_MEDIA_OPERATION;

struct mcp_resp_t {
  uint32_t event;
  uint16_t handle;
  uint16_t status;
  RemoteDevice *remoteDevice;
  tGATTS_RSP rsp_value;
  tMCP_MEDIA_OPERATION oper;
};

typedef struct mcp_resp_t mcp_resp_t;

class McpServer {
  public:
  virtual ~McpServer() = default;
  static void Initialize(bluetooth::mcp_server::McpServerCallbacks* callbacks, Uuid ap_id);
  static void CleanUp();
  static McpServer* Get();
  static bool isMcpServiceRunnig();
  virtual void MediaState(uint8_t state) = 0;
  virtual void MediaPlayerName(uint8_t* player_name) = 0;
  virtual void MediaControlPointOpcodeSupported(uint32_t feature) = 0;
  virtual void TrackChanged(bool status) = 0;
  virtual void TrackDuration(int32_t duration) = 0;
  virtual void TrackTitle(uint8_t* title) = 0;
  virtual void TrackPosition(int32_t position) = 0;
  virtual void PlayingOrderSupported(uint16_t order) = 0;
  virtual void PlayingOrder(uint32_t value) = 0;
  virtual void SetActiveDevice(const RawAddress& address, int setId) = 0;
  virtual void ContentControlId(uint32_t ccid) = 0;
  virtual void DisconnectMcp(const RawAddress& address) = 0;
  virtual void BondStateChange(const RawAddress& address, int state) = 0;
};

#endif // BTA_MCP_API_H
