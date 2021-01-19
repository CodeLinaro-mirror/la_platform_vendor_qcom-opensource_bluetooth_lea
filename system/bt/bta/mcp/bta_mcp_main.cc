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



/******************************************************************************
 *
 *  This file contains the MCP server main functions and state machine.
 *
 ******************************************************************************/

#include "bta_api.h"
#include "bt_target.h"
#include "bta_mcp_api.h"
#include "btm_int.h"
#include "device/include/controller.h"
#include "osi/include/properties.h"
#include "bta_sys.h"

#include <base/bind.h>
#include <base/callback.h>
#include <base/logging.h>
#include <base/location.h>
#include <hardware/bluetooth.h>
#include <base/strings/string_number_conversions.h>
#include <vector>
#include <string.h>

using bluetooth::Uuid;

class McpServerImpl;
static McpServerImpl *instance;

//global variable
mcsServerServiceInfo_t mcsServerServiceInfo;
MediaPlayerInfo_t mediaPlayerInfo;

void HandleMcsEvent(uint32_t event, void* param);

typedef base::Callback<void(uint8_t status, int server_if,
                             std::vector<btgatt_db_element_t> service)>
                            OnMcpServiceAdded;

static void OnMcpServiceAddedCb(uint8_t status, int serverIf,
                              std::vector<btgatt_db_element_t> service);

/* Media state handlers */
static bool MediaStateInactiveHandler(uint32_t event, void* param, uint8_t state);
static bool MediaStatePauseHandler(uint32_t event, void* param, uint8_t state);
static bool MediaStatePlayingHandler(uint32_t event, void* param, uint8_t state);
static bool MediaStateSeekingHandler(uint32_t event, void* param, uint8_t state);

/* Connection state machine handlers */
static bool DeviceStateConnectionHandler(uint32_t event, void* param, uint8_t state);
//static bool DeviceStateDisConnectingHandler(uint32_t event, void* param);
static bool DeviceStateDisconnectedHandler(uint32_t event, void* param, uint8_t state);


// To-Do : Move to header file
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


  int media_control_point_opcode(int data) {
    int event = 0;
    if (data & MCP_MEDIA_CONTROL_PLAY) {
      event = MCP_MEDIA_CONTROL_PLAY_REQ;
    } else if (data & MCP_MEDIA_CONTROL_PAUSE) {
      event = MCP_MEDIA_CONTROL_PAUSE_REQ;
    } else if (data & MCP_MEDIA_CONTROL_FAST_REWIND) {
      event = MCP_MEDIA_CONTROL_FAST_REWIND_REQ;
    } else if (data & MCP_MEDIA_CONTROL_FAST_FORWARD) {
      event = MCP_MEDIA_CONTROL_FAST_FORWARD_REQ;
    } else if (data & MCP_MEDIA_CONTROL_STOP) {
      event = MCP_MEDIA_CONTROL_STOP_REQ;
    } else if (data & MCP_MEDIA_CONTROL_NEXT_TRACK_REQ) {
      event = MCP_MEDIA_CONTROL_NEXT_TRACK_REQ;
    } else if (data & MCP_MEDIA_CONTROL_PREVIOUS_TRACK) {
      event = MCP_MEDIA_CONTROL_PREVIOUS_TRACK_REQ;
    } else if (data & MCP_MEDIA_CONTROL_MOVE_RELATIVE) {
      event = MCP_MEDIA_CONTROL_MOVE_RELATIVE_REQ;
    } else
      LOG(INFO) << "opcode not matched or not supported";
    return event;
  }

  int playing_order_opcode(int data) {
    int event = 0;
    if (data & MCP_PLAYING_OREDR_SHUFFLE_REPEAT) {
      event = MCP_PLAYING_OREDR_SHUFFLE_REPEAT_REQ;
    } else
      LOG(INFO) << "opcode not matched or not supported";
    return event;
  }

class RemoteDevices {
 private:
   ActiveDevice activeDevice;
   //int max_connection;
 public:
  bool Add(RemoteDevice device) {
    if (devices.size() == MAX_MCP_CONNECTION) {
      return false;
    }
    if (FindByAddress(device.peer_bda) != nullptr) return false;
      device.DeviceStateHandlerPointer[MCP_DISCONNECTED] = DeviceStateDisconnectedHandler;
      device.DeviceStateHandlerPointer[MCP_CONNECTED] = DeviceStateConnectionHandler;
      devices.push_back(device);
      return true;
  }

  void Remove(RawAddress& address) {
    for (auto it = devices.begin(); it != devices.end();) {
      if (it->peer_bda != address) {
        ++it;
        continue;
      }

      it = devices.erase(it);
      return;
    }
  }

  RemoteDevice* FindByAddress(const RawAddress& address) {
    auto iter = std::find_if(devices.begin(), devices.end(),
                             [&address](const RemoteDevice& device) {
                               return device.peer_bda == address;
                             });

    return (iter == devices.end()) ? nullptr : &(*iter);
  }

  RemoteDevice* FindByConnId(uint16_t conn_id) {
    auto iter = std::find_if(devices.begin(), devices.end(),
                             [&conn_id](const RemoteDevice& device) {
                               return device.conn_id == conn_id;
                             });

    return (iter == devices.end()) ? nullptr : &(*iter);
  }

  size_t size() { return (devices.size()); }

  std::vector<RemoteDevice> GetRemoteDevices() {
    return devices;
  }
  std::vector<RemoteDevice> FindNotifyDevices(uint16_t handle) {
    std::vector<RemoteDevice> notify_devices;
    for (size_t it = 0; it != devices.size(); it++){
      if(mcsServerServiceInfo.media_state_handle == handle &&
        devices[it].media_state_notify) {
        notify_devices.push_back(devices[it]);
      } else if(mcsServerServiceInfo.media_player_name_handle == handle &&
        devices[it].media_player_name_notify) {
        notify_devices.push_back(devices[it]);
      } else if(mcsServerServiceInfo.media_control_point_handle == handle &&
        devices[it].media_control_point_notify) {
        notify_devices.push_back(devices[it]);
      } else if(mcsServerServiceInfo.track_changed_handle == handle &&
        devices[it].track_changed_notify) {
        notify_devices.push_back(devices[it]);
      } else if(mcsServerServiceInfo.track_title_handle == handle &&
        devices[it].track_title_notify) {
        notify_devices.push_back(devices[it]);
      } else if(mcsServerServiceInfo.track_duration_handle == handle &&
        devices[it].track_duration_notify) {
        notify_devices.push_back(devices[it]);
      } else if(mcsServerServiceInfo.track_position_handle == handle &&
        devices[it].track_position_notify) {
        notify_devices.push_back(devices[it]);
      } else if(mcsServerServiceInfo.playing_order_handle == handle &&
        devices[it].playing_order_notify) {
        notify_devices.push_back(devices[it]);
      }
    }
    return notify_devices;
  }
  void AddSetActiveDevice(tMCP_SET_ACTIVE_DEVICE *device) {
    if (device->set_id == activeDevice.set_id) {
      activeDevice.address.push_back(device->address);
    } else {
      activeDevice.address.clear();
      activeDevice.set_id = device->set_id;
      activeDevice.address.push_back(device->address);
    }
  }

  bool FindActiveDevice(RemoteDevice *remoteDevice) {
    bool flag = false;
    for (auto& it : activeDevice.address) {
      if(remoteDevice->peer_bda == it) {
        flag = true;
        break;
      }
    }
    return flag;
  }

  std::vector<RemoteDevice> devices;
};


class McpServerImpl : public McpServer {
  bluetooth::mcp_server::McpServerCallbacks* callbacks;
  Uuid app_uuid;

  public:
     RemoteDevices remoteDevices;
     virtual ~McpServerImpl() = default;


  McpServerImpl(bluetooth::mcp_server::McpServerCallbacks* callback, Uuid uuid)
        :callbacks(callback),
     app_uuid(uuid){
    LOG(INFO) << "McpServerImpl gatts app register";
    HandleMcsEvent(MCP_INIT_EVENT, &app_uuid);

  }

  void SetActiveDevice(const RawAddress& address, int setId) {
    LOG(INFO) << __func__ ;
    tMCP_SET_ACTIVE_DEVICE SetActiveDeviceOp;
    SetActiveDeviceOp.set_id = setId;
    SetActiveDeviceOp.address = address;
    HandleMcsEvent(MCP_ACTIVE_DEVICE_UPDATE, &SetActiveDeviceOp);
  }

  void MediaState(uint8_t state) {
    LOG(INFO) << __func__ << " state: " << state;
    tMCP_MEDIA_STATE MediaStateOp;
    MediaStateOp.state = state;
    HandleMcsEvent(MCP_MEDIA_STATE_UPDATE, &MediaStateOp);
  }

  void MediaPlayerName(uint8_t* player_name) {
    LOG(INFO) << __func__;
    tMCP_MEDIA_PLAYER_NAME MediaPlayerNameOp;
    MediaPlayerNameOp.name = player_name;
    MediaPlayerNameOp.len = strlen((char *)player_name);
    HandleMcsEvent(MCP_MEDIA_PLAYER_NAME_UPDATE, &MediaPlayerNameOp);
  }

  void MediaControlPointOpcodeSupported(uint32_t feature) {
    LOG(INFO) << __func__;
    tMCP_MEDIA_OPCODE_SUPPORT MediaControlPointOpcodeSupportedOp;
    MediaControlPointOpcodeSupportedOp.supported = feature;
    HandleMcsEvent(MCP_MEDIA_SUPPORTED_OPCODE_UPDATE, &MediaControlPointOpcodeSupportedOp);
  }

  void TrackChanged(bool status) {
    LOG(INFO) << __func__;
    tMCP_TRACK_CHANGED TrackChangedOp;
    TrackChangedOp.status = status;
    HandleMcsEvent(MCP_TRACK_CHANGED_UPDATE, &TrackChangedOp);
  }

  void TrackTitle(uint8_t* track_name) {
    LOG(INFO) << __func__;
    tMCP_TRACK_TITLE TrackTitleOp;
    TrackTitleOp.title = track_name;
    TrackTitleOp.len = strlen((char *)track_name);
    HandleMcsEvent(MCP_TRACK_TITLE_UPDATE, &TrackTitleOp);
  }

  void TrackDuration(int32_t duration) {
    LOG(INFO) << __func__;
    tMCP_TRACK_DURATION TrackDurationOp;
    TrackDurationOp.duration = duration;
    HandleMcsEvent(MCP_TRACK_DURATION_UPDATE, &TrackDurationOp);
  }

  void TrackPosition(int32_t position) {
    LOG(INFO) << __func__;
    tMCP_TRACK_POSTION TrackPositionOp;
    TrackPositionOp.position = position;
    HandleMcsEvent(MCP_TRACK_POSITION_UPDATE, &TrackPositionOp);
  }

  void PlayingOrderSupported(uint16_t order) {
    LOG(INFO) << __func__;
    tMCP_PLAYING_ORDER_SUPPORT PlayingOrderSupportedOp;
    PlayingOrderSupportedOp.order_supported = order;
    HandleMcsEvent(MCP_PLAYING_ORDER_SUPPORTED_UPDATE, &PlayingOrderSupportedOp);
  }

  void PlayingOrder(uint32_t value) {
    LOG(INFO) << __func__;
    tMCP_PLAYING_ORDER PlayingOrderOp;
    PlayingOrderOp.order = value;
    HandleMcsEvent(MCP_PLAYING_ORDER_UPDATE, &PlayingOrderOp);
  }

  void ContentControlId(uint32_t ccid) {
    LOG(INFO) << __func__;
    tMCP_CONTENT_CONTROL_ID ContentControlIdOp;
    ContentControlIdOp.ccid = ccid;
    HandleMcsEvent(MCP_CCID_UPDATE, &ContentControlIdOp);
  }

  void DisconnectMcp(const RawAddress& bd_addr) {
    LOG(INFO) << __func__;
    tMCP_CONNECTION_CLOSE ConnectClosingOp;
    ConnectClosingOp.addr = bd_addr;
    HandleMcsEvent(MCP_CONNECTION_CLOSE_EVENT, &ConnectClosingOp);
  }

  void BondStateChange(const RawAddress& bd_addr, int state) {
    LOG(INFO) << __func__;
    tMCP_BOND_STATE_CHANGE BondStateChangeOP;
    BondStateChangeOP.addr = bd_addr;
    BondStateChangeOP.state = state;
    HandleMcsEvent(MCP_BOND_STATE_CHANGE_EVENT, &BondStateChangeOP);
  }

  void OnConnectionStateChange(uint8_t state, const RawAddress& address) {
    LOG(INFO) << __func__ << "   bta";
    callbacks->OnConnectionStateChange(state, address);
    LOG(INFO) << __func__;
  }

  void MediaControlPointChangeReq(uint8_t state, const RawAddress& address) {
    callbacks->MediaControlPointChangeReq(state, address);
    LOG(INFO) << __func__;
  }

  void TrackPositionChangeReq(int32_t position) {
    callbacks->TrackPositionChangeReq(position);
    LOG(INFO) << __func__;
  }

  void PlayingOrderChangeReq(uint16_t playingOrder) {
    callbacks->PlayingOrderChangeReq(playingOrder);
    LOG(INFO) << __func__;
  }

};


void McpServer::CleanUp() {
  HandleMcsEvent(MCP_CLEANUP_EVENT, NULL);
  delete instance;
  instance = nullptr;
}

McpServer* McpServer::Get() {
  CHECK(instance);
  return instance;
}

void  McpServer::Initialize(bluetooth::mcp_server::McpServerCallbacks* callbacks, Uuid uuid) {
  if (instance) {
  LOG(ERROR) << "Already initialized!";
  } else {
     instance = new McpServerImpl(callbacks, uuid);
  }
}



bool McpServer::isMcpServiceRunnig() { return instance; }

static std::vector<btgatt_db_element_t> McpAddService(int server_if) {

  std::vector<btgatt_db_element_t> mcs_services;
  //service
  btgatt_db_element_t service;
  service.uuid = MCS_UUID;
  service.type = BTGATT_DB_PRIMARY_SERVICE;
  mcs_services.push_back(service);
  mcsServerServiceInfo.mcs_service_uuid = service.uuid;

  //media state service
  btgatt_db_element_t mcs_media_state_char;// = {0};
  mcs_media_state_char.uuid = GMCS_MEDIA_STATE_UUID;
  mcs_media_state_char.type = BTGATT_DB_CHARACTERISTIC;
  mcs_media_state_char.properties = 18; //read 0x2 + notify 0x10
  mcs_media_state_char.permissions = 0x1; //read 0x01
  mcs_services.push_back(mcs_media_state_char);
  mcsServerServiceInfo.media_state_uuid = mcs_media_state_char.uuid;

  //1st desc
  btgatt_db_element_t desc1;
  desc1.uuid = DESCRIPTOR_UUID;
  desc1.type = BTGATT_DB_DESCRIPTOR;
  desc1.permissions = 17;
  mcs_services.push_back(desc1);

  //media supported feature
  btgatt_db_element_t mcs_media_opcode_supported_char;
  mcs_media_opcode_supported_char.uuid = GMCS_MEDIA_CONTROL_POINT_OPCODE_SUPPORTED;
  mcs_media_opcode_supported_char.type = BTGATT_DB_CHARACTERISTIC;
  mcs_media_opcode_supported_char.properties = 18; //read 0x2 + notify 0x10
  mcs_media_opcode_supported_char.permissions = 0x1; //read 0x01

  mcs_services.push_back(mcs_media_opcode_supported_char);
  mcsServerServiceInfo.media_control_point_opcode_supported_uuid =
    mcs_media_opcode_supported_char.uuid;

  //2nd desc
  btgatt_db_element_t desc2;
  desc2.uuid = DESCRIPTOR_UUID;
  desc2.type = BTGATT_DB_DESCRIPTOR;
  desc2.permissions = 17;
  //use shortByteValue byte array for this desc
  mcs_services.push_back(desc2);

  ////media player name
  btgatt_db_element_t mcs_media_player_name_char;
  mcs_media_player_name_char.uuid = GMCS_MEDIA_PLAYER_NAME_UUID;
  mcs_media_player_name_char.type = BTGATT_DB_CHARACTERISTIC;
  mcs_media_player_name_char.properties = 18; //read 0x2 + notify 0x10
  mcs_media_player_name_char.permissions = 0x01; //read 0x01
  mcs_services.push_back(mcs_media_player_name_char);
  mcsServerServiceInfo.media_player_name_uuid = mcs_media_player_name_char.uuid;

  //3rd desc
  btgatt_db_element_t desc3;
  desc3.uuid = DESCRIPTOR_UUID;
  desc3.type = BTGATT_DB_DESCRIPTOR;
  desc3.permissions = 17;
  //use shortByteValue byte array for this desc
  mcs_services.push_back(desc3);

  //media control point
  btgatt_db_element_t mcs_media_control_point_char;
  mcs_media_control_point_char.uuid = GMCS_MEDIA_CONTROL_POINT;
  mcs_media_control_point_char.type = BTGATT_DB_CHARACTERISTIC;
  mcs_media_control_point_char.properties = 0x18; //write 0x8 + notify 0x10
  mcs_media_control_point_char.permissions = 0x10; //write 0x010

  mcs_services.push_back(mcs_media_control_point_char);

  mcsServerServiceInfo.media_player_name_uuid = mcs_media_control_point_char.uuid;

  //4th desc
  btgatt_db_element_t desc4;
  desc4.uuid = DESCRIPTOR_UUID;
  desc4.type = BTGATT_DB_DESCRIPTOR;
  desc4.permissions = 17;
  mcs_services.push_back(desc4);

  btgatt_db_element_t track_changed_char;// = {0};
  track_changed_char.uuid = GMCS_TRACK_CHANGED;
  track_changed_char.type = BTGATT_DB_CHARACTERISTIC;
  track_changed_char.properties = 0x10; //notify 0x10
  track_changed_char.permissions = 0x01; //read 0x01 //<TBD> need to change in notify

  mcs_services.push_back(track_changed_char);
  mcsServerServiceInfo.track_changed_uuid = track_changed_char.uuid;

  //5th desc
  btgatt_db_element_t desc5;
  desc5.uuid = DESCRIPTOR_UUID;
  desc5.type = BTGATT_DB_DESCRIPTOR;
  desc5.permissions = 17;
  mcs_services.push_back(desc5);

  btgatt_db_element_t track_title_char;
  track_title_char.uuid = GMCS_TRACK_TITLE;// bluetooth::Uuid::GetRandom();
  track_title_char.type = BTGATT_DB_CHARACTERISTIC;
  track_title_char.properties = 0x12; //read 0x2 + notify 0x10
  track_title_char.permissions = 0x1; //read 0x01

  mcs_services.push_back(track_title_char);
  mcsServerServiceInfo.track_title_uuid = track_title_char.uuid;

  //6th desc
  btgatt_db_element_t desc6;
  desc6.uuid = DESCRIPTOR_UUID;
  desc6.type = BTGATT_DB_DESCRIPTOR;
  desc6.permissions = 17;
  mcs_services.push_back(desc6);


  btgatt_db_element_t track_duration_char;
  track_duration_char.uuid = GMCS_TRACK_DURATION;
  track_duration_char.type = BTGATT_DB_CHARACTERISTIC;
  track_duration_char.properties = 0x12; //read 0x2 + notify 0x10
  track_duration_char.permissions = 0x1; //read 0x01

  mcs_services.push_back(track_duration_char);
  mcsServerServiceInfo.track_duration_uuid = track_duration_char.uuid;

  //7th desc
  btgatt_db_element_t desc7;
  desc7.uuid = DESCRIPTOR_UUID;
  desc7.type = BTGATT_DB_DESCRIPTOR;
  desc7.permissions = 17;
  mcs_services.push_back(desc7);

  btgatt_db_element_t track_position_char;
  track_position_char.uuid = GMCS_TRACK_POSITION;
  track_position_char.type = BTGATT_DB_CHARACTERISTIC;
  track_position_char.properties = 26; //write 0x8 + read 0x2 + notify 0x10
  track_position_char.permissions = 0x11; //write 0x010

  mcs_services.push_back(track_position_char);
  mcsServerServiceInfo.track_position_uuid = track_position_char.uuid;

  //8th desc
  btgatt_db_element_t desc8;
  desc8.uuid = DESCRIPTOR_UUID;
  desc8.type = BTGATT_DB_DESCRIPTOR;
  desc8.permissions = 17;
  mcs_services.push_back(desc8);

  btgatt_db_element_t playing_order_supported_char;
  playing_order_supported_char.uuid = GMCS_PLAYING_ORDER_SUPPORTED;
  playing_order_supported_char.type = BTGATT_DB_CHARACTERISTIC;
  playing_order_supported_char.properties = 0x2; // read 0x2
  playing_order_supported_char.permissions = 0x1; //read 0x01

  mcs_services.push_back(playing_order_supported_char);
  mcsServerServiceInfo.playing_order_supported_uuid = playing_order_supported_char.uuid;

  btgatt_db_element_t playing_order_char;
  playing_order_char.uuid = GMCS_PLAYING_ORDER;
  playing_order_char.type = BTGATT_DB_CHARACTERISTIC;
  playing_order_char.properties = 0x1A; //write 0x8+ read 0x2 + notify 0x10
  playing_order_char.permissions = 0x11; //read 0x01+ write x10

  mcs_services.push_back(playing_order_char);
  mcsServerServiceInfo.playing_order_uuid = playing_order_char.uuid;

  //10th desc
  btgatt_db_element_t desc10;
  desc10.uuid = DESCRIPTOR_UUID;
  desc10.type = BTGATT_DB_DESCRIPTOR;
  desc10.permissions = 17;
  mcs_services.push_back(desc10);

  btgatt_db_element_t ccid_char;
  ccid_char.uuid = GMCS_CONTENT_CONTROLID;
  ccid_char.type = BTGATT_DB_CHARACTERISTIC;
  ccid_char.properties = 18; // read 0x2 + notify 0x10
  ccid_char.permissions = 0x1; //read 0x01

  mcs_services.push_back(ccid_char);
  mcsServerServiceInfo.ccid_uuid = ccid_char.uuid;

  return mcs_services;
}


static void OnMcpServiceAddedCb(uint8_t status, int serverIf,
                                std::vector<btgatt_db_element_t> service) {

  if (service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GATT_SERVER) ||
      service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GAP_SERVER)) {
    LOG(INFO) << "%s: Attempt to register restricted service"<< __func__;
    return;
  }
  for(int i=0; i< (int)service.size(); i++) {

    if (service[i].uuid == MCS_UUID) {
      LOG(INFO) << __func__ << " mcs service added attr handle " << service[i].attribute_handle;
    } else if (service[i].uuid == GMCS_MEDIA_STATE_UUID) {

      mcsServerServiceInfo.media_state_handle = service[i++].attribute_handle;
      mcsServerServiceInfo.media_state_desc = service[i].attribute_handle;
      LOG(INFO) << __func__ << " media_state_handle" <<
      mcsServerServiceInfo.media_state_handle;
      LOG(INFO) << __func__ << " media_state_handle desc" <<
      mcsServerServiceInfo.media_state_desc;
   } else if(service[i].uuid == GMCS_MEDIA_CONTROL_POINT_OPCODE_SUPPORTED) {
     mcsServerServiceInfo.media_control_point_opcode_supported_handle =
         service[i++].attribute_handle;
     LOG(INFO) << __func__ << " media_control_point_opcode_supported_handle register" <<
         mcsServerServiceInfo.media_control_point_opcode_supported_handle;
      mcsServerServiceInfo.media_control_point_opcode_supported_desc =
         service[i].attribute_handle;
     LOG(INFO) << __func__ << " media_control_point_opcode_supported_handle desc register" <<
         mcsServerServiceInfo.media_control_point_opcode_supported_desc;

    } else if(service[i].uuid == GMCS_MEDIA_PLAYER_NAME_UUID) {
      mcsServerServiceInfo.media_player_name_handle =
          service[i++].attribute_handle;
      LOG(INFO) << __func__ << " media_player_name_handle GMCS_MEDIA_PLAYER_NAME_UUID register"
          << mcsServerServiceInfo.media_player_name_handle;
      mcsServerServiceInfo.media_player_name_desc =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << " media_player_name_handle GMCS_MEDIA_PLAYER_NAME_UUID desc"
          << mcsServerServiceInfo.media_player_name_desc;
    } else if(service[i].uuid == GMCS_MEDIA_CONTROL_POINT) {
      mcsServerServiceInfo.media_control_point_handle =
          service[i++].attribute_handle;
      LOG(INFO) << __func__ << " media_control_point_handle GMCS_MEDIA_CONTROL_POINT register"
          << mcsServerServiceInfo.media_control_point_handle;
      mcsServerServiceInfo.media_control_point_desc =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << " media_control_point_handle GMCS_MEDIA_CONTROL_POINT desc"
          << mcsServerServiceInfo.media_control_point_desc;
    } else if(service[i].uuid == GMCS_TRACK_CHANGED) {
      mcsServerServiceInfo.track_changed_handle =
          service[i++].attribute_handle;
      LOG(INFO) << __func__ << "track_changed_handle GMCS_TRACK_CHANGED register"
          << mcsServerServiceInfo.track_changed_handle;
      mcsServerServiceInfo.track_changed_desc =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << "track_changed_handle GMCS_TRACK_CHANGED desc"
          << mcsServerServiceInfo.track_changed_desc;
    } else if(service[i].uuid == GMCS_TRACK_TITLE) {
      mcsServerServiceInfo.track_title_handle =
          service[i++].attribute_handle;
      LOG(INFO) << __func__ << "track_title_handle GMCS_TRACK_TITLE register"
          << mcsServerServiceInfo.track_title_handle;
      mcsServerServiceInfo.track_title_desc =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << "track_title_handle GMCS_TRACK_TITLE desc"
         << mcsServerServiceInfo.track_title_desc;
    } else if(service[i].uuid == GMCS_TRACK_DURATION) {
      mcsServerServiceInfo.track_duration_handle =
          service[i++].attribute_handle;

      LOG(INFO) << __func__ << "track_duration_handle GMCS_TRACK_DURATION register"
        << mcsServerServiceInfo.track_duration_handle;
      mcsServerServiceInfo.track_duration_desc =
        service[i].attribute_handle;

      LOG(INFO) << __func__ << "track_duration_handle GMCS_TRACK_DURATION desc"
        << mcsServerServiceInfo.track_duration_desc;

    } else if(service[i].uuid == GMCS_TRACK_POSITION) {
      mcsServerServiceInfo.track_position_handle =
        service[i++].attribute_handle;
      LOG(INFO) << __func__ << "track_position_handle GMCS_TRACK_POSITION register"
        << mcsServerServiceInfo.track_position_handle;
      mcsServerServiceInfo.track_position_desc =
        service[i].attribute_handle;
      LOG(INFO) << __func__ << "track_position_handle GMCS_TRACK_POSITION desc"
        << mcsServerServiceInfo.track_position_handle;

    } else if(service[i].uuid == GMCS_PLAYING_ORDER_SUPPORTED) {
      mcsServerServiceInfo.playing_order_supported_handle =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << "playing_order_supported_handle GMCS_PLAYING_ORDER_SUPPORTED register"
          << mcsServerServiceInfo.playing_order_supported_handle;
    } else if(service[i].uuid == GMCS_PLAYING_ORDER) {
      mcsServerServiceInfo.playing_order_handle =
          service[i++].attribute_handle;
      LOG(INFO) << __func__ << "playing_order_handle GMCS_PLAYING_ORDER register"
          << mcsServerServiceInfo.playing_order_handle;
      mcsServerServiceInfo.playing_order_desc =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << "playing_order_handle GMCS_PLAYING_ORDER desc"
          << mcsServerServiceInfo.playing_order_desc;
    } else if(service[i].uuid == GMCS_CONTENT_CONTROLID) {
      mcsServerServiceInfo.ccid_handle =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << "ccid_handle GMCS_CONTENT_CONTROLID register" <<
          mcsServerServiceInfo.ccid_handle;
    }
  } //for
}


void BTMcpCback(tBTA_GATTS_EVT event, tBTA_GATTS* param) {
  HandleMcsEvent((uint32_t)event, param);
}

//mcs handle event
void HandleMcsEvent(uint32_t event, void* param) {
  LOG(INFO) << __func__ << "   mcs handle" << " event " << event;
  tBTA_GATTS* p_data = NULL;
  mcp_resp_t *rsp = (mcp_resp_t *)osi_malloc(sizeof(mcp_resp_t));
  if (rsp == NULL) {
    LOG(INFO) << __func__ << " mcs handle return rsp not allocated ";
    return;
  }
  uint8_t status = BT_STATUS_SUCCESS;
  rsp->event = MCP_NONE_EVENT;
  switch (event) {

    case MCP_INIT_EVENT:
    {
       // Uuid app_uuid = (Uuid)*param;
      Uuid aap_uuid = bluetooth::Uuid::GetRandom();
      mediaPlayerInfo.media_state = MCP_STATE_INACTIVE;
      mediaPlayerInfo.MediaStateHandlerPointer[MCP_STATE_INACTIVE] =
          MediaStateInactiveHandler;
      mediaPlayerInfo.MediaStateHandlerPointer[MCP_STATE_PAUSE] =
          MediaStatePauseHandler;
      mediaPlayerInfo.MediaStateHandlerPointer[MCP_STATE_PLAYING] =
          MediaStatePlayingHandler;
      mediaPlayerInfo.MediaStateHandlerPointer[MCP_STATE_SEEKING] =
          MediaStateSeekingHandler;

      mediaPlayerInfo.media_supported_feature = 0;
      mediaPlayerInfo.ccid = 0;
      mediaPlayerInfo.duration = 0xFFFFFFFF;
      mediaPlayerInfo.position = 0xFFFFFFFF;
      mediaPlayerInfo.track_changed = false;
      mediaPlayerInfo.playing_order_value = 0;
      mediaPlayerInfo.playing_order_supported = 0;
      //adding app with random uuid
      BTA_GATTS_AppRegister(aap_uuid, BTMcpCback, true);
      break;
    }

    case MCP_CLEANUP_EVENT:
    {
      //initiate disconnection to all connected device
      //unregister APP
      BTA_GATTS_AppDeregister(mcsServerServiceInfo.server_if);
      break;
    }
    case BTA_GATTS_REG_EVT:
    {
       p_data = (tBTA_GATTS*)param;
       if (p_data->reg_oper.status == BT_STATUS_SUCCESS) {
           mcsServerServiceInfo.server_if = p_data->reg_oper.server_if;
         std::vector<btgatt_db_element_t> service;
         service = McpAddService(mcsServerServiceInfo.server_if);
         if (service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GATT_SERVER) ||
                 service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GAP_SERVER)) {
           LOG(INFO) << __func__ << "   service app register uuid is not valid";
           break;
         }
         LOG(INFO) << __func__ << "   service app register";
         BTA_GATTS_AddService(mcsServerServiceInfo.server_if, service, base::Bind(&OnMcpServiceAddedCb));
       }
       break;
    }

    case BTA_GATTS_DEREG_EVT:
    {
      break;
    }

  case BTA_GATTS_CONF_EVT: {
      p_data = (tBTA_GATTS*)param;
         //<TBD> indication support is not required as per mcp spec
      break;
    }

    case BTA_GATTS_CONGEST_EVT:
    {
      p_data = (tBTA_GATTS*)param;
      RemoteDevice *remoteDevice;
      remoteDevice = instance->remoteDevices.FindByConnId(p_data->congest.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << "   connection entry not found conn_id :"
          << p_data->congest.conn_id;
        break;
      }
     // rsp->ConngestionOp.status = p_data->req_data.status;
      rsp->remoteDevice = remoteDevice;
      rsp->oper.CongestionOp.congested = p_data->congest.congested;
      rsp->event = MCP_CONGESTION_UPDATE;
      break;
    }
    case BTA_GATTS_MTU_EVT: {
      p_data = (tBTA_GATTS*)param;

      RemoteDevice *remoteDevice;
      remoteDevice = instance->remoteDevices.FindByConnId(p_data->congest.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << "   connection entry not found conn_id :"
          << p_data->congest.conn_id;
        break;
      }
      rsp->event = MCP_MTU_UPDATE;
      rsp->remoteDevice = remoteDevice;
      rsp->oper.MtuOp.mtu = p_data->req_data.p_data->mtu;
      break;
    }
    case BTA_GATTS_CONNECT_EVT: {

      p_data = (tBTA_GATTS*)param;
      LOG(INFO) << __func__ << "   remote devices connected";
      //<TBD> need to discuss how to get encryption support
    /*
    #if (!defined(BTA_SKIP_BLE_START_ENCRYPTION) || BTA_SKIP_BLE_START_ENCRYPTION == FALSE)
        btif_gatt_check_encrypted_link(p_data->conn.remote_bda,
                                     p_data->conn.transport);
    #endif*/
      RemoteDevice remoteDevice;
      memset(&remoteDevice, 0, sizeof(remoteDevice));
      if(instance->remoteDevices.FindByAddress(p_data->conn.remote_bda)) {
      LOG(INFO) << __func__ << "  remote devices already there is connected list";
        status = BT_STATUS_FAIL;
        return;
      }
      remoteDevice.peer_bda = p_data->conn.remote_bda;
      remoteDevice.conn_id = p_data->conn.conn_id;
      if(instance->remoteDevices.Add(remoteDevice) == false) {
        LOG(INFO) << __func__ << "  remote device is not added : max connection reached";
        //<TBD> need to check disconnection required
        break;
      }
      remoteDevice.state = MCP_DISCONNECTED;

      LOG(INFO) << __func__ << "   remote devices connected conn_id: "<< remoteDevice.conn_id <<
         "bd_addr " << remoteDevice.peer_bda;
      rsp->remoteDevice = instance->remoteDevices.FindByAddress(p_data->conn.remote_bda);
      if ( rsp->remoteDevice == NULL) {
        LOG(INFO) << __func__ ;
        break;
      }
      rsp->event = MCP_CONNECTION;
      break;
    }

    case BTA_GATTS_CLOSE_EVT:
    case BTA_GATTS_DISCONNECT_EVT: {
      p_data = (tBTA_GATTS*)param;
      LOG(INFO) << __func__ << "   remote devices disconnected conn_id " << p_data->conn.conn_id;
      RemoteDevice *remoteDevice;
      remoteDevice = instance->remoteDevices.FindByConnId(p_data->conn.conn_id);
      if((!remoteDevice) ) {
        status = BT_STATUS_FAIL;
        break;
      }

      rsp->remoteDevice = remoteDevice;
      rsp->event = MCP_DISCONNECTION;
      LOG(INFO) << __func__ << "  disconnected conn_id " << p_data->conn.conn_id;
      break;
    }

    case BTA_GATTS_STOP_EVT:
      //<TBD> not required
      break;

    case BTA_GATTS_DELELTE_EVT:
      //<TBD> not required
      break;

    case BTA_GATTS_READ_CHARACTERISTIC_EVT: {

      p_data = (tBTA_GATTS*)param;
      std::vector<uint8_t> value;
      RemoteDevice *remoteDevice =
          instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
      LOG(INFO) << __func__ << " charateristcs read handle " <<
          p_data->req_data.p_data->read_req.handle <<" trans_id : " <<
          p_data->req_data.trans_id;

      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " device not found ignore read operation";
        status = BT_STATUS_FAIL;
        break;
      }

      LOG(INFO) <<"   offset: " << p_data->req_data.p_data->read_req.offset <<
          " long : " << p_data->req_data.p_data->read_req.is_long;

      tGATTS_RSP rsp_struct;
      rsp_struct.attr_value.auth_req  = 0;
      rsp_struct.attr_value.handle = p_data->req_data.p_data->read_req.handle;
      rsp_struct.attr_value.offset = p_data->req_data.p_data->read_req.offset;

      if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.media_state_handle) {
        rsp_struct.attr_value.len = sizeof(mediaPlayerInfo.media_state);
        *(uint8_t *)rsp_struct.attr_value.value =  (uint8_t)mediaPlayerInfo.media_state;
        LOG(INFO) << __func__ << " media_state_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
           mcsServerServiceInfo.media_control_point_opcode_supported_handle) {
        rsp_struct.attr_value.len = sizeof(mediaPlayerInfo.media_supported_feature);
        *(uint32_t*)rsp_struct.attr_value.value = (uint32_t)mediaPlayerInfo.media_supported_feature;
        LOG(INFO) << __func__ << " media_control_point_opcode_supported_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.media_player_name_handle) {
        rsp_struct.attr_value.len = strlen((char *)mediaPlayerInfo.player_name);
        memcpy(rsp_struct.attr_value.value, mediaPlayerInfo.player_name, rsp_struct.attr_value.len);
        LOG(INFO) << __func__ << " media_player_name_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.track_title_handle) {
          rsp_struct.attr_value.len = strlen((char *)mediaPlayerInfo.title);
        memcpy(rsp_struct.attr_value.value, mediaPlayerInfo.title,
            rsp_struct.attr_value.len);
        LOG(INFO) << __func__ << " track_title_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.track_position_handle) {
        rsp_struct.attr_value.len = sizeof(mediaPlayerInfo.position);
        *(int *)rsp_struct.attr_value.value = (int)mediaPlayerInfo.position;
        LOG(INFO) << __func__ << " track_position_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.track_duration_handle) {
        rsp_struct.attr_value.len = sizeof(mediaPlayerInfo.duration);
        *(int *)rsp_struct.attr_value.value = (int)mediaPlayerInfo.duration;
        LOG(INFO) << __func__ << " track_duration_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.ccid_handle) {
        rsp_struct.attr_value.len = sizeof(mediaPlayerInfo.ccid);
        *(uint32_t *)rsp_struct.attr_value.value = (uint32_t)mediaPlayerInfo.ccid;
        LOG(INFO) << __func__ << " ccid_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.playing_order_supported_handle) {
        rsp_struct.attr_value.len = sizeof(mediaPlayerInfo.playing_order_supported);
        *(uint16_t *)rsp_struct.attr_value.value = (uint16_t)mediaPlayerInfo.playing_order_supported;
            LOG(INFO) << __func__ << " playing_order_supported_handle read";
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.playing_order_handle) {
        rsp_struct.attr_value.len = sizeof(mediaPlayerInfo.playing_order_value);
        *(uint16_t *)rsp_struct.attr_value.value = (uint16_t)mediaPlayerInfo.playing_order_value;
            LOG(INFO) << __func__ << " playing_order_handle read";
      } else {
        LOG(INFO) << __func__ << " read request for unknow handle" << p_data->req_data.p_data->read_req.handle;
        status = BT_STATUS_FAIL;
        break;
      }
      LOG(INFO) << __func__ << " read request handle" << p_data->req_data.p_data->read_req.handle <<
        "connection id" << p_data->req_data.conn_id;
      rsp->oper.ReadOp.char_handle = rsp_struct.attr_value.handle;
      rsp->oper.ReadOp.trans_id = p_data->req_data.trans_id;
      rsp->oper.ReadOp.status = BT_STATUS_SUCCESS;
      rsp->event = MCP_READ_RSP;
      rsp->remoteDevice = remoteDevice;

      memcpy((void*)&rsp->rsp_value, &rsp_struct, sizeof(rsp_struct));
        //BTA_GATTS_SendRsp(p_data->req_data.conn_id, p_data->req_data.trans_id, BT_STATUS_SUCCESS, &rsp_struct);
      break;
    }

    case BTA_GATTS_READ_DESCRIPTOR_EVT: {
      LOG(INFO) << __func__ << "  read descriptor";
      p_data = (tBTA_GATTS*)param;
      LOG(INFO) << __func__ << "  charateristcs read desc handle " <<
          p_data->req_data.p_data->read_req.handle << " offset : "
          << p_data->req_data.p_data->read_req.offset;
      RemoteDevice *remoteDevice =
          instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " device not found ignore write";
        status = BT_STATUS_FAIL;
        break;
      }
      uint16_t data = 0x00;
      if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.media_state_desc) {
        LOG(INFO) << __func__ << " media_state_desc read";
        data = remoteDevice->media_state_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.media_control_point_desc) {
        LOG(INFO) << __func__ << " media_control_point_desc read";
        data = remoteDevice->media_control_point_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.media_control_point_opcode_supported_desc) {
        LOG(INFO) << __func__ << " media_control_point_opcode_supported_desc read";
        data = remoteDevice->media_control_point_opcode_supported_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.media_player_name_desc) {
        LOG(INFO) << __func__ << " media_player_name_desc read";
        data = remoteDevice->media_player_name_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.track_changed_desc) {
        LOG(INFO) << __func__ << " track_changed_desc read";
        data = remoteDevice->track_changed_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.track_title_desc) {
        LOG(INFO) << __func__ << " track_title_desc read";
        data = remoteDevice->track_title_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.track_position_desc) {
        LOG(INFO) << __func__ << " track_position_desc read";
        data = remoteDevice->track_position_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.track_duration_desc) {
        LOG(INFO) << __func__ << " track_duration_desc read";
        data = remoteDevice->track_duration_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          mcsServerServiceInfo.playing_order_desc) {
        LOG(INFO) << __func__ << " playing_order_desc read";
        data = remoteDevice->playing_order_notify;
      } else {
        LOG(INFO) << __func__ << " read request for unknown handle" << p_data->req_data.p_data->read_req.handle;
        status = BT_STATUS_FAIL;
        break;
      }
      rsp->rsp_value.attr_value.auth_req  = 0;
      rsp->rsp_value.attr_value.handle = p_data->req_data.p_data->read_req.handle;
      rsp->rsp_value.attr_value.offset = p_data->req_data.p_data->read_req.offset;
      *(uint16_t *)rsp->rsp_value.attr_value.value = (uint16_t)data;
      rsp->rsp_value.attr_value.len = sizeof(data);
      //mcp response
      rsp->oper.ReadDescOp.desc_handle = p_data->req_data.p_data->read_req.handle;
      rsp->oper.ReadDescOp.trans_id = p_data->req_data.trans_id;
      rsp->oper.ReadDescOp.status = BT_STATUS_SUCCESS;
      rsp->remoteDevice = remoteDevice;
      rsp->event = MCP_DESCRIPTOR_READ_RSP;
      break;
    }

    case BTA_GATTS_WRITE_CHARACTERISTIC_EVT: {
      p_data = (tBTA_GATTS*)param;
        const auto& req = p_data->req_data.p_data->write_req;
      LOG(INFO) << __func__ << " write characteristics len :" << req.len << "value "<< req.value[0];
      RemoteDevice *remoteDevice =
          instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " device not found ignore write";
        status = BT_STATUS_FAIL;
        break;
      }
      if ( status != BT_STATUS_FAIL) {
        rsp->oper.WriteOp.char_handle = req.handle;
        rsp->oper.WriteOp.trans_id = p_data->req_data.trans_id;
        rsp->oper.WriteOp.status = BT_STATUS_SUCCESS;
        rsp->remoteDevice = remoteDevice;
        rsp->oper.WriteOp.need_rsp = req.need_rsp;
        rsp->oper.WriteOp.offset = req.offset; //<TBD> need to check requirement
        memcpy(&rsp->oper.WriteOp.data, req.value, req.len);
        rsp->event = MCP_WRITE_RSP;
      }
      break;
    }

    case BTA_GATTS_WRITE_DESCRIPTOR_EVT: {
      p_data = (tBTA_GATTS* )param;
      uint16_t handle = 0;
      uint16_t req_value = 0;
      const auto& req = p_data->req_data.p_data->write_req;
      RemoteDevice *remoteDevice =
           instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " device not found ignore notification";
        break;
      }
      req_value = *(uint16_t* )req.value;
      //need to initialized with proper error code
      int status = BT_STATUS_SUCCESS;
      LOG(INFO) << __func__ << "   write descriptor :" << req.handle <<
         "is resp: " << req.need_rsp << "is prep: " << req.is_prep << " value " << req_value;

      if(req.handle ==
          mcsServerServiceInfo.media_state_desc) {
        LOG(INFO) << __func__ << " media_state_desc descriptor write";
        remoteDevice->media_state_notify = req_value;
        rsp->oper.WriteDescOp.value.push_back(mediaPlayerInfo.media_state);
        handle = mcsServerServiceInfo.media_state_handle;
      } else if(req.handle ==
        mcsServerServiceInfo.media_player_name_desc) {
        remoteDevice->media_player_name_notify = req_value;
        LOG(INFO) << __func__ << " media_player_name_desc descriptor write";
        rsp->oper.WriteDescOp.value.assign(mediaPlayerInfo.player_name,
            mediaPlayerInfo.player_name + strlen((char*)mediaPlayerInfo.player_name));
        handle = mcsServerServiceInfo.media_player_name_handle;
      } else if(req.handle ==
        mcsServerServiceInfo.media_control_point_desc) {
            remoteDevice->media_control_point_notify = req_value;
        LOG(INFO) << __func__ << " media_player_name_desc descriptor write";
        rsp->oper.WriteDescOp.value.push_back(mediaPlayerInfo.media_ctrl_point);
        handle = mcsServerServiceInfo.media_control_point_handle;
      } else if(req.handle ==
        mcsServerServiceInfo.media_control_point_opcode_supported_desc) {
            remoteDevice->media_control_point_opcode_supported_notify = req_value;
        LOG(INFO) << __func__ << " media_control_point_opcode_supported_desc descriptor write";
        //rsp->oper.WriteDescOp.value.push_back(mediaPlayerInfo.media_control_point_opcode_supported_notify);
        handle = mcsServerServiceInfo.media_control_point_opcode_supported_handle;
      } else if(req.handle ==
          mcsServerServiceInfo.track_changed_desc) {
        remoteDevice->track_changed_notify = req_value;
        handle = mcsServerServiceInfo.track_changed_handle;
        LOG(INFO) << __func__ << " track_changed_desc descriptor write";

        rsp->oper.WriteDescOp.value.push_back(mediaPlayerInfo.track_changed);
      } else if(req.handle ==
          mcsServerServiceInfo.track_title_desc) {
        remoteDevice->track_title_notify = req_value;
        handle = mcsServerServiceInfo.track_title_handle;
        LOG(INFO) << __func__ << " track_title_desc descriptor write";
        rsp->oper.WriteDescOp.value.assign(mediaPlayerInfo.title, mediaPlayerInfo.title + strlen((char*)mediaPlayerInfo.title));
      } else if(req.handle ==
        mcsServerServiceInfo.track_position_desc) {
        remoteDevice->track_position_notify   = req_value;
        LOG(INFO) << __func__ << " track_position_desc descriptor write";

        rsp->oper.WriteDescOp.value.push_back(mediaPlayerInfo.position);
        handle = mcsServerServiceInfo.track_title_handle;
      } else if(req.handle ==
          mcsServerServiceInfo.track_duration_desc) {
        remoteDevice->track_duration_notify   = req_value;
        LOG(INFO) << __func__ << " track_duration_desc descriptor write";
        rsp->oper.WriteDescOp.value.push_back(mediaPlayerInfo.duration);
        handle = mcsServerServiceInfo.track_duration_handle;

      } else if(req.handle ==
          mcsServerServiceInfo.playing_order_desc) {
        remoteDevice->playing_order_notify = req_value;
        LOG(INFO) << __func__ << " playing_order_desc descriptor write";
        rsp->oper.WriteDescOp.value.push_back(mediaPlayerInfo.playing_order_value);
        handle = mcsServerServiceInfo.playing_order_handle;
      } else {
        LOG(INFO) << __func__ << "  descriptor write not matched ";
        status = 4; //<TBD>need to check error code
      }
      rsp->oper.WriteDescOp.desc_handle = req.handle;
      rsp->oper.WriteDescOp.char_handle = handle;
      rsp->oper.WriteDescOp.trans_id = p_data->req_data.trans_id;
      rsp->oper.WriteDescOp.status = status;
      rsp->oper.WriteDescOp.need_rsp = req.need_rsp;
      rsp->oper.WriteDescOp.notification = req_value;
      rsp->event = MCP_DESCRIPTOR_WRITE_RSP;
      rsp->remoteDevice = remoteDevice;
      break;
    }

    case BTA_GATTS_EXEC_WRITE_EVT: {
      p_data = (tBTA_GATTS*)param;
      //<TBD> need to check requirement
      break;
    }

    case BTA_GATTS_PHY_UPDATE_EVT: {
      p_data = (tBTA_GATTS*)param;
      RemoteDevice *remoteDevice =
        instance->remoteDevices.FindByConnId(p_data->phy_update.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " device not found ignore phy update"
            << p_data->phy_update.status;
        status = BT_STATUS_FAIL;
        break;
      }
      rsp->event = MCP_PHY_UPDATE;
      rsp->oper.PhyOp.rx_phy = p_data->phy_update.rx_phy;
      rsp->oper.PhyOp.tx_phy = p_data->phy_update.tx_phy;
      rsp->remoteDevice = remoteDevice;
      break;
    }

    case BTA_GATTS_CONN_UPDATE_EVT: {
      p_data = (tBTA_GATTS*)param;
      RemoteDevice *remoteDevice =
        instance->remoteDevices.FindByConnId(p_data->phy_update.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " connection update device not found";
        break;
      }
      LOG(INFO) << __func__ << " connection update status" << p_data->phy_update.status;
      rsp->event = MCP_CONNECTION_UPDATE;
      rsp->oper.ConnectionUpdateOp.remoteDevice = remoteDevice;
      rsp->oper.ConnectionUpdateOp.remoteDevice->latency = p_data->conn_update.latency;
      rsp->oper.ConnectionUpdateOp.remoteDevice->timeout = p_data->conn_update.timeout;
      rsp->oper.ConnectionUpdateOp.remoteDevice->interval = p_data->conn_update.interval;
      rsp->oper.ConnectionUpdateOp.status = p_data->conn_update.status;
      rsp->remoteDevice = remoteDevice;
      break;
    }

    case MCP_ACTIVE_DEVICE_UPDATE:
    {
      tMCP_SET_ACTIVE_DEVICE *data = (tMCP_SET_ACTIVE_DEVICE *)param;
      LOG(INFO) << __func__ << " MCP_ACTIVE_DEVICE_UPDATE address " << data->address;
      if (instance->remoteDevices.FindByAddress(data->address) != NULL) {
        instance->remoteDevices.AddSetActiveDevice(data);
      }
      break;
    }

    case MCP_MEDIA_STATE_UPDATE:
    {
      tMCP_MEDIA_STATE *data = (tMCP_MEDIA_STATE *) param;
      mediaPlayerInfo.media_state = data->state;
      LOG(INFO) << __func__ << " MCP_MEDIA_STATE_UPDATE state: " << mediaPlayerInfo.media_state;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.media_state_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.media_state);
      break;
    }

    case MCP_MEDIA_PLAYER_NAME_UPDATE:
    {
      LOG(INFO) << __func__ << " MCP_MEDIA_PLAYER_NAME_UPDATE";
      char *data = (char*) param;
      uint16_t len = strlen(data);
      memcpy(mediaPlayerInfo.player_name, data, len);
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.media_player_name_handle;
      rsp->oper.MediaUpdateOp.data.assign(mediaPlayerInfo.player_name,
          mediaPlayerInfo.player_name + len);
      break;
    }

    case MCP_MEDIA_SUPPORTED_OPCODE_UPDATE:
    {
      tMCP_MEDIA_OPCODE_SUPPORT *data = (tMCP_MEDIA_OPCODE_SUPPORT *)param;

      LOG(INFO) << __func__ << " MCP_MEDIA_SUPPORTED_OPCODE_UPDATE";
      mediaPlayerInfo.media_supported_feature = data->supported;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.media_control_point_opcode_supported_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.media_supported_feature);
      break;
    }
    case MCP_PLAYING_ORDER_SUPPORTED_UPDATE:
    {
      LOG(INFO) << __func__ << " MCP_PLAYING_ORDER_SUPPORTED_UPDATE";
      tMCP_PLAYING_ORDER_SUPPORT *data = (tMCP_PLAYING_ORDER_SUPPORT *) param;
      mediaPlayerInfo.playing_order_supported = data->order_supported;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle =
          mcsServerServiceInfo.media_control_point_opcode_supported_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.playing_order_supported);
      break;
    }

    case MCP_PLAYING_ORDER_UPDATE:
    {
      LOG(INFO) << __func__ << " MCP_PLAYING_ORDER_UPDATE";
      tMCP_PLAYING_ORDER *data = (tMCP_PLAYING_ORDER *) param;
      mediaPlayerInfo.playing_order_value = data->order;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.playing_order_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.playing_order_value);
      break;
    }

    case MCP_TRACK_CHANGED_UPDATE:
    {
      LOG(INFO) << __func__ << " MCP_TRACK_CHANGED_UPDATE";
      tMCP_TRACK_CHANGED *data = (tMCP_TRACK_CHANGED *) param;
      mediaPlayerInfo.track_changed = data->status;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.track_changed_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.track_changed);
      break;
    }

    case MCP_TRACK_POSITION_UPDATE:
    {
      LOG(INFO) << __func__ << " MCP_TRACK_POSITION_UPDATE";
      tMCP_TRACK_POSTION *data = (tMCP_TRACK_POSTION*) param;
      mediaPlayerInfo.position = data->position;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.track_position_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.track_changed);
      break;
    }

    case MCP_TRACK_DURATION_UPDATE:
    {
      LOG(INFO) << __func__ << "   MCP_TRACK_DURATION_UPDATE";
      tMCP_TRACK_DURATION* data = (tMCP_TRACK_DURATION *) param;
      mediaPlayerInfo.duration = (int)data->duration;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->rsp_value.handle = mcsServerServiceInfo.track_duration_handle;
      rsp->handle = mcsServerServiceInfo.track_duration_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.duration);
      break;
    }

    case MCP_TRACK_TITLE_UPDATE:
    {
      LOG(INFO) << __func__ << "   MCP_TRACK_TITLE_UPDATE";
      tMCP_TRACK_TITLE *data = (tMCP_TRACK_TITLE*) param;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.track_title_handle;
      memcpy(mediaPlayerInfo.title, data->title, data->len);
      rsp->oper.MediaUpdateOp.data.assign(mediaPlayerInfo.title,
      mediaPlayerInfo.title + data->len);
      break;
    }
    case MCP_CCID_UPDATE:
    {
      LOG(INFO) << __func__ << " MCP_CCID_UPDATE";
      tMCP_CONTENT_CONTROL_ID *data = (tMCP_CONTENT_CONTROL_ID *) param;
      mediaPlayerInfo.ccid = (uint32_t)data->ccid;
      rsp->event = MCP_NOTIFY_ALL;
      rsp->handle = mcsServerServiceInfo.ccid_handle;
      rsp->oper.MediaUpdateOp.data.push_back(mediaPlayerInfo.ccid);
      break;
    }

    case MCP_CONNECTION_CLOSE_EVENT:
    {
      LOG(INFO) << __func__ << " MCP_CONNECTION_CLOSE_EVENT";
      tMCP_CONNECTION_CLOSE* p_data = (tMCP_CONNECTION_CLOSE *)param;
      RemoteDevice* remoteDevice = instance->remoteDevices.FindByAddress(p_data->addr);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " address is not in list";
        break;
      }
      rsp->event = MCP_CONNECTION_CLOSE_EVENT;
      rsp->remoteDevice = remoteDevice;
      break;
    }

    case MCP_BOND_STATE_CHANGE_EVENT:
    {
      LOG(INFO) << __func__ << " MCP_BOND_STATE_CHANGE_EVENT";
      tMCP_BOND_STATE_CHANGE* p_data = (tMCP_BOND_STATE_CHANGE *)param;
      RemoteDevice* remoteDevice = instance->remoteDevices.FindByAddress(p_data->addr);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " address is not in list";
        break;
      }
      instance->remoteDevices.Remove(p_data->addr);
      break;
    }
    default:
      LOG(INFO) << __func__ << " event not matched !!";
      break;
  }

  if(rsp->event != MCP_NONE_EVENT) {
    LOG(INFO) << __func__ << " event to media handler " << rsp->event;
    mediaPlayerInfo.MediaStateHandlerPointer[mediaPlayerInfo.media_state](rsp->event, rsp, mediaPlayerInfo.media_state);
  }
  if(rsp) {
    LOG(INFO) << __func__ << "free rsp data";
    osi_free(rsp);
  }
}


bool MediaStateInactiveHandler(uint32_t event, void* param, uint8_t state) {

  mcp_resp_t *p_data = (mcp_resp_t *)param;

  RemoteDevice *device = p_data->remoteDevice;
  LOG(INFO) << __func__ << " inactive mcs handle event "<< p_data->event;
  switch(p_data->event) {
    case MCP_NOTIFY_ALL: {

      std::vector<RemoteDevice>notifyDevices = instance->remoteDevices.FindNotifyDevices(p_data->handle);
      std::vector<RemoteDevice>::iterator it;
      LOG(INFO) << __func__ << " Notify all handle "<< p_data->handle;
      if (notifyDevices.size() <= 0) {
        LOG(INFO) << __func__ << " No device register for notification";
    break;
      }
      for (it = notifyDevices.begin(); it != notifyDevices.end(); it++){
      LOG(INFO) << __func__ << " Notify all handle device id " << it->conn_id;
      p_data->remoteDevice = instance->remoteDevices.FindByConnId(it->conn_id);
        it->DeviceStateHandlerPointer[it->state](p_data->event, p_data, it->state);
      }
      break;
    }
    case MCP_WRITE_RSP: {
      LOG(INFO) << __func__ << "Ignore other request as player is not active";
      //need to ignore write rsp beacuse no player is active
      p_data->rsp_value.attr_value.len = 0;
      BTA_GATTS_SendRsp(device->conn_id, p_data->oper.WriteOp.trans_id,
          MCP_MEDIA_PLAYER_INACTIVE, &p_data->rsp_value);
      break;
    }
    case MCP_READ_RSP:
    case MCP_DESCRIPTOR_READ_RSP:
    case MCP_DESCRIPTOR_WRITE_RSP:
    case MCP_CONGESTION_UPDATE:
    case MCP_CONNECTION_UPDATE:
    case MCP_PHY_UPDATE:
    case MCP_CONNECTION:
    case MCP_CONNECTION_CLOSE_EVENT:
    case MCP_DISCONNECTION:
    case MCP_BOND_STATE_CHANGE_EVENT:
      LOG(INFO) << __func__ << " calling device state" << device->state;
      device = p_data->remoteDevice;
      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data, device->state);
      break;

    default:
      LOG(INFO) << __func__ << "  event is not in list";
      break;
    }

  return BT_STATUS_SUCCESS;
}



bool MediaStatePlayingHandler(uint32_t event, void* param, uint8_t state) {
  LOG(INFO) << __func__ << " playing mcs handle event "<< event;
  mcp_resp_t *p_data = (mcp_resp_t *)param;
  RemoteDevice *device = p_data->remoteDevice;
  switch(event) {
    case MCP_NOTIFY_ALL: {
      LOG(INFO) << __func__ << " Notify all handle "<< p_data->handle;
      std::vector<RemoteDevice>notifyDevices = instance->remoteDevices.FindNotifyDevices(p_data->handle);
      std::vector<RemoteDevice>::iterator it;
      if (notifyDevices.size() <= 0) {
        LOG(INFO) << __func__ << " No device register for notification";
      }
      for (it = notifyDevices.begin(); it != notifyDevices.end(); it++){
        LOG(INFO) << __func__ << " Notify all handle device id " << it->conn_id;
        p_data->remoteDevice = instance->remoteDevices.FindByConnId(it->conn_id);
        it->DeviceStateHandlerPointer[it->state](p_data->event, p_data, it->state);
      }
      break;
    }

    case MCP_WRITE_RSP: {
      int data = p_data->oper.WriteOp.data;
      if(p_data->handle == mcsServerServiceInfo.playing_order_handle) {

        LOG(INFO) << __func__ << " playing_order_handle write";
        //assuming first value will be opcode value

        if (mediaPlayerInfo.playing_order_supported & data) {
          instance->PlayingOrderChangeReq(data & mediaPlayerInfo.playing_order_value);
        } else {
          LOG(INFO) << __func__ << " ignore playing_order_handle write feature is not supported";
          break;
        }
      } else if (p_data->handle == mcsServerServiceInfo.media_control_point_handle) {
        if (!(data == MCP_MEDIA_CONTROL_PAUSE &&
            instance->remoteDevices.FindActiveDevice(p_data->remoteDevice))) {
          LOG(INFO) << __func__ << " media control point write received from inactive device";
          break;
        }
        if(data != MCP_MEDIA_CONTROL_PLAY &&
            mediaPlayerInfo.media_supported_feature & data) {

          instance->MediaControlPointChangeReq((uint32_t)data, device->peer_bda);
          LOG(INFO) << __func__ << "media_control_point_handle write ";
        } else {
          LOG(INFO) << __func__ << " ignore media_control_point_handle write feature is not supported";
          break;
        }

      } else if (p_data->handle == mcsServerServiceInfo.track_position_handle) {
          if(mediaPlayerInfo.position != (uint32_t)data) {
            instance->TrackPositionChangeReq(data);
            LOG(INFO) << __func__ << " track_position_handle write";

          } else {
            LOG(INFO) << __func__ << " ignore track_position_handle write";
            break;
          }
      }

      LOG(INFO) << __func__ << "player state is playing";
      p_data->rsp_value.attr_value.len = 0;
      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data, device->state);
      break;
    }
    case MCP_READ_RSP:
    case MCP_DESCRIPTOR_READ_RSP:
    case MCP_DESCRIPTOR_WRITE_RSP:
    case MCP_CONGESTION_UPDATE:
    case MCP_CONNECTION_UPDATE:
    case MCP_PHY_UPDATE:
    case MCP_CONNECTION:
    case MCP_DISCONNECTION:
    case MCP_CONNECTION_CLOSE_EVENT:
    case MCP_BOND_STATE_CHANGE_EVENT:
      device = p_data->remoteDevice;
      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data, device->state);
      break;

      default:
      break;
  }
  return BT_STATUS_SUCCESS;
}

bool MediaStateSeekingHandler(uint32_t event, void* param, uint8_t state) {
  LOG(INFO) << __func__ << "  mcs handle seeking state" << " event "<< event;
  mcp_resp_t *p_data = (mcp_resp_t *)param;
  RemoteDevice *device = p_data->remoteDevice;
  switch(event) {
    case MCP_NOTIFY_ALL: {
      LOG(INFO) << __func__ << " Notify all handle "<< p_data->handle;
      std::vector<RemoteDevice>notifyDevices =
          instance->remoteDevices.FindNotifyDevices(p_data->handle);
      if (notifyDevices.size() <= 0) {
        LOG(INFO) << __func__ << " No device register for notification";
        break;
      }
      std::vector<RemoteDevice>::iterator it;
      for (it = notifyDevices.begin(); it != notifyDevices.end(); it++){
        p_data->remoteDevice = instance->remoteDevices.FindByConnId(it->conn_id);
        it->DeviceStateHandlerPointer[it->state](p_data->event, p_data, it->state);
        LOG(INFO) << __func__ << " Notify all handle device id " << it->conn_id;
      }

      break;
    }

    case MCP_WRITE_RSP: {
      int data = p_data->oper.WriteOp.data;
      if (p_data->handle == mcsServerServiceInfo.playing_order_handle) {
          LOG(INFO) << __func__ << " playing_order_handle write";
          //assuming first value will be opcode value

          if (mediaPlayerInfo.playing_order_supported & data) {
            instance->PlayingOrderChangeReq(data & mediaPlayerInfo.playing_order_value);
          } else {
            LOG(INFO) << __func__ << " ignore playing_order_handle write feature is not supported";
            break;
          }
      } else if (p_data->handle == mcsServerServiceInfo.media_control_point_handle) {
        if (!(data == MCP_MEDIA_CONTROL_PAUSE &&
            data == MCP_MEDIA_CONTROL_PLAY &&
            instance->remoteDevices.FindActiveDevice(p_data->remoteDevice))) {
          LOG(INFO) << __func__ << " media control point write received from inactive device";
          break;
        }
        if(data != MCP_MEDIA_CONTROL_FAST_FORWARD && data != MCP_MEDIA_CONTROL_FAST_REWIND &&
        data != MCP_MEDIA_CONTROL_MOVE_RELATIVE &&
        mediaPlayerInfo.media_supported_feature & data) {

          instance->MediaControlPointChangeReq(data, device->peer_bda);
          LOG(INFO) << __func__ << "media_control_point_handle write ";
        } else {
          LOG(INFO) << __func__ << " ignore media_control_point_handle write feature is not supported";
          break;
        }

      } else if (p_data->handle == mcsServerServiceInfo.track_position_handle) {
        if(mediaPlayerInfo.position != (uint32_t)data) {
          instance->TrackPositionChangeReq(data);
          LOG(INFO) << __func__ << " track_position_handle write";
        } else {
          LOG(INFO) << __func__ << " ignore track_position_handle write";
          break;
        }
      }

      LOG(INFO) << __func__ << " media player state is seeking";
      p_data->rsp_value.attr_value.len = 0;

      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data, device->state);
      break;
    }
    case MCP_READ_RSP:
    case MCP_DESCRIPTOR_READ_RSP:
    case MCP_DESCRIPTOR_WRITE_RSP:
    case MCP_CONGESTION_UPDATE:
    case MCP_CONNECTION_UPDATE:
    case MCP_PHY_UPDATE:
    case MCP_CONNECTION:
    case MCP_DISCONNECTION:
    case MCP_CONNECTION_CLOSE_EVENT:
    case MCP_BOND_STATE_CHANGE_EVENT:
      device = p_data->remoteDevice;
      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data, device->state);
      break;

    default:
      break;
  }
  return BT_STATUS_SUCCESS;
}


bool MediaStatePauseHandler(uint32_t event, void* param, uint8_t state) {
  LOG(INFO) << __func__ << " mcs handle pause state" << " event "<< event;

  mcp_resp_t *p_data = (mcp_resp_t *)param;
  RemoteDevice *device = p_data->remoteDevice;
  switch(event) {
    case MCP_NOTIFY_ALL: {
      LOG(INFO) << __func__ << " Notify all handle "<< p_data->handle;
      std::vector<RemoteDevice>notifyDevices = instance->remoteDevices.FindNotifyDevices(p_data->handle);
      std::vector<RemoteDevice>::iterator it;
      if (notifyDevices.size() <= 0) {
        LOG(INFO) << __func__ << " No device register for notification";
      }
      for (it = notifyDevices.begin(); it != notifyDevices.end(); it++){
        p_data->remoteDevice = instance->remoteDevices.FindByConnId(it->conn_id);
        it->DeviceStateHandlerPointer[it->state](p_data->event, p_data, it->state);
        LOG(INFO) << __func__ << " Notify all handle device id " << it->conn_id;

      }
      break;
    }

    case MCP_WRITE_RSP: {

      int data = p_data->oper.WriteOp.data;
      if(p_data->handle == mcsServerServiceInfo.playing_order_handle) {

        LOG(INFO) << __func__ << " playing_order_handle write";
          //assuming first value will be opcode value

        if (mediaPlayerInfo.playing_order_supported & data) {
          instance->PlayingOrderChangeReq(data & mediaPlayerInfo.playing_order_value);
        } else {
          LOG(INFO) << __func__ << " ignore playing_order_handle write feature is not supported";
          break;
        }
      } else if (p_data->handle == mcsServerServiceInfo.media_control_point_handle) {
        if (!(data == MCP_MEDIA_CONTROL_PLAY &&
           instance->remoteDevices.FindActiveDevice(p_data->remoteDevice))) {
          LOG(INFO) << __func__ << " media control point write received from inactive device";
          break;
        }
        if (data != MCP_MEDIA_CONTROL_PAUSE &&
        mediaPlayerInfo.media_supported_feature & data) {
        //<TBD> MCP_MEDIA_CONTROL_STOP need to check for stop
          instance->MediaControlPointChangeReq(data, device->peer_bda);
          LOG(INFO) << __func__ << "media_control_point_handle write ";
        } else {
          LOG(INFO) << __func__ << " ignore media_control_point_handle write feature is not supported";
          break;
        }

      } else if (p_data->handle == mcsServerServiceInfo.track_position_handle) {
        if(mediaPlayerInfo.position != (uint32_t)data) {
          instance->TrackPositionChangeReq(data);
          LOG(INFO) << __func__ << " track_position_handle write";

        } else {
          LOG(INFO) << __func__ << " ignore track_position_handle write";
          break;
        }
      }

      LOG(INFO) << __func__ << " media player state is paused";
      p_data->rsp_value.attr_value.len = 0;

      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data, device->state);
      break;
    }
    case MCP_READ_RSP:
    case MCP_DESCRIPTOR_READ_RSP:
    case MCP_DESCRIPTOR_WRITE_RSP:
    case MCP_CONGESTION_UPDATE:
    case MCP_CONNECTION_UPDATE:
    case MCP_PHY_UPDATE:
    case MCP_CONNECTION:
    case MCP_DISCONNECTION:
    case MCP_CONNECTION_CLOSE_EVENT:
    case MCP_BOND_STATE_CHANGE_EVENT:
      device = p_data->remoteDevice;
      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data, device->state);
      break;

      default:
      break;
  }
  return BT_STATUS_SUCCESS;
}

bool DeviceStateConnectionHandler(uint32_t event, void* param, uint8_t state) {
  LOG(INFO) << __func__ << "  device connected handle " << event;
  mcp_resp_t *p_data = (mcp_resp_t *) param;
  switch (event) {
    case MCP_NOTIFY_ALL: {
      LOG(INFO) << __func__ << "  device notify all ";
      BTA_GATTS_HandleValueIndication(p_data->remoteDevice->conn_id, p_data->handle,
              p_data->oper.MediaUpdateOp.data, false);
      break;
    }

    case MCP_READ_RSP:
      LOG(INFO) << __func__ << "  device MCP_READ_RSP update " << event;
      BTA_GATTS_SendRsp(p_data->remoteDevice->conn_id, p_data->oper.ReadOp.trans_id,
          BT_STATUS_SUCCESS, &p_data->rsp_value);

      break;

    case MCP_DESCRIPTOR_READ_RSP:

      LOG(INFO) << __func__ << "  device MCP_DESCRIPTOR_READ_RSP update " << event;
      BTA_GATTS_SendRsp(p_data->remoteDevice->conn_id, p_data->oper.ReadDescOp.trans_id,
          BT_STATUS_SUCCESS, &p_data->rsp_value);

      break;

    case MCP_DESCRIPTOR_WRITE_RSP: {
      LOG(INFO) << __func__ << "  device MCP_DESCRIPTOR_WRITE_RSP update rsp :" << p_data->oper.WriteDescOp.need_rsp;
      tGATTS_RSP rsp_struct;
      rsp_struct.attr_value.handle = p_data->rsp_value.attr_value.handle;
      rsp_struct.attr_value.offset = p_data->rsp_value.attr_value.offset;
      if (p_data->remoteDevice->congested == false &&
            p_data->oper.WriteDescOp.need_rsp) {
      //send rsp to write
        LOG(INFO) << __func__ << " gatt send rsp";
        BTA_GATTS_SendRsp(p_data->remoteDevice->conn_id, p_data->oper.WriteDescOp.trans_id,
            p_data->oper.WriteDescOp.status, &rsp_struct);
      }
      if (!p_data->oper.WriteDescOp.status && p_data->remoteDevice->congested == false &&
        p_data->oper.WriteDescOp.notification) {
      //notify update to register device
        BTA_GATTS_HandleValueIndication(p_data->remoteDevice->conn_id, p_data->oper.WriteDescOp.char_handle,
              p_data->oper.WriteDescOp.value, false);
      } else {
        LOG(INFO) << __func__ << " notification disable  handle :" << p_data->oper.WriteDescOp.char_handle;
      }
      break;
    }

    case MCP_WRITE_RSP: {
      LOG(INFO) << __func__ << " device MCP_WRITE_RSP update " << event;
      bool need_rsp = p_data->oper.WriteOp.need_rsp;
      if (need_rsp) {
      BTA_GATTS_SendRsp(p_data->remoteDevice->conn_id, p_data->oper.WriteOp.char_handle,
          BT_STATUS_SUCCESS, &p_data->rsp_value);
      }
      break;
    }

    case MCP_CONNECTION_UPDATE: {
      LOG(INFO) << __func__ << " device cconnection update " << event;
      break;
    }

    case MCP_PHY_UPDATE: {
      LOG(INFO) << __func__ << " device MCP_PHY_UPDATE update " << event;
      p_data->remoteDevice->rx_phy = p_data->oper.PhyOp.rx_phy;
      p_data->remoteDevice->tx_phy = p_data->oper.PhyOp.tx_phy;
      break;
    }

    case MCP_MTU_UPDATE: {
      LOG(INFO) << __func__ << " device MCP_MTU_UPDATE update " << event;
      p_data->remoteDevice->mtu = p_data->oper.MtuOp.mtu;
      break;
    }

    case MCP_CONGESTION_UPDATE: {
      LOG(INFO) << __func__ << " device MCP_CONGESTION_UPDATE update " << event;
      p_data->remoteDevice->congested = p_data->oper.CongestionOp.congested;
     //<TBD> need to add queue if required
      break;
    }

    case MCP_DISCONNECTION: {
      LOG(INFO) << __func__ << "  device event MCP_DISCONNECTION remove ";
      instance->remoteDevices.Remove(p_data->remoteDevice->peer_bda);
      instance->OnConnectionStateChange(MCP_DISCONNECTED, p_data->remoteDevice->peer_bda);
      break;
    }

    case MCP_CONNECTION_CLOSE_EVENT: {
      LOG(INFO) << __func__ << "  device connection closing";
        // Close active connection
      if (p_data->remoteDevice->conn_id != 0)
        BTA_GATTS_Close(p_data->remoteDevice->conn_id);
      else
        BTA_GATTS_CancelOpen(mcsServerServiceInfo.server_if, p_data->remoteDevice->peer_bda, true);

      // Cancel pending background connections
      BTA_GATTS_CancelOpen(mcsServerServiceInfo.server_if, p_data->remoteDevice->peer_bda, false);
      break;
    }

    case MCP_BOND_STATE_CHANGE_EVENT:
      LOG(INFO) << __func__ << "Bond state change : ";
      instance->remoteDevices.Remove(p_data->remoteDevice->peer_bda);
      break;

    default:
      LOG(INFO) << __func__ << "  event not matched";
      break;
  }

  return BT_STATUS_SUCCESS;
}


bool DeviceStateDisconnectedHandler(uint32_t event, void* param, uint8_t state) {
  LOG(INFO) << __func__ << "  device disconnected handle " << event;
  mcp_resp_t *p_data = (mcp_resp_t *) param;
  switch (event) {
    case MCP_CONNECTION: {
      LOG(INFO) << __func__ << "  connection processing " << event;
      p_data->remoteDevice->state = MCP_CONNECTED;
      p_data->remoteDevice->media_state_notify = 0x00;
      p_data->remoteDevice->media_player_name_notify = 0x00;
      p_data->remoteDevice->media_control_point_notify = 0x00;
      p_data->remoteDevice->track_changed_notify = 0x00;
      p_data->remoteDevice->track_duration_notify = 0x00;
      p_data->remoteDevice->track_title_notify = 0x00;
      p_data->remoteDevice->track_position_notify = 0x00;
      p_data->remoteDevice->playing_order_notify = 0x00;
      p_data->remoteDevice->congested = false;
      // p_data->remoteDevice->conn_id;

      p_data->remoteDevice->timeout = 0;
      p_data->remoteDevice->latency = 0;
      p_data->remoteDevice->interval = 0;
      p_data->remoteDevice->rx_phy = 0;
      p_data->remoteDevice->tx_phy = 0;
      instance->OnConnectionStateChange(MCP_CONNECTED, p_data->remoteDevice->peer_bda);
      break;
    }

    case MCP_MTU_UPDATE:
    case MCP_PHY_UPDATE:
    case MCP_READ_RSP:
    case MCP_DESCRIPTOR_READ_RSP:
    case MCP_WRITE_RSP:
    case MCP_DESCRIPTOR_WRITE_RSP:
    case MCP_NOTIFY_ALL:
    case MCP_CONGESTION_UPDATE:
    case MCP_DISCONNECTION:
    case MCP_CONNECTION_CLOSE_EVENT:
    case MCP_BOND_STATE_CHANGE_EVENT:
    default:
      //ignore event
      LOG(INFO) << __func__ << "  Ignore event " << event;
      break;
  }
  return BT_STATUS_SUCCESS;
}
