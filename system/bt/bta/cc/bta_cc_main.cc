/*
 * Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 * Not a contribution
 */
/*
 * Copyright (C) 2003-2012 Broadcom Corporation
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 */
/******************************************************************************
 *
 *  This is the main implementation file for the BTA  LE audio call Gateway.
 *
 ******************************************************************************/

#include "bta_api.h"
#include "bt_target.h"
#include "bta_cc_api.h"
#include "btm_int.h"
#include "device/include/controller.h"

#include "osi/include/properties.h"
#include "osi/include/allocator.h"
#include "osi/include/osi.h"
#include "bta_sys.h"

#include <vector>
#include <iostream>
#include <string.h>
#include <base/bind.h>
#include <base/callback.h>
#include <base/logging.h>
#include <base/location.h>
#include <hardware/bluetooth.h>

#include <base/strings/string_number_conversions.h>

#include <vector>
#include <string.h>

using bluetooth::Uuid;
/*****************************************************************************
 * Constants and types
 ****************************************************************************/


class CallControllerImpl;
CallControllerImpl *cc_instance;

Uuid CALL_CONTROL_SERVER_UUID = Uuid::FromString("00009fe1-0000-1000-8000-00805F9B34FB");
Uuid GTBS_CALL_STATE_UUID = Uuid::FromString("00009fc1-0000-1000-8000-00805F9B34FB");
Uuid GTBS_CALL_CONTROL_POINT_OPTIONAL_OPS = Uuid::FromString("00009fbc2-0000-1000-8000-00805F9B34FB");
Uuid GTBS_CALL_BEARER_NAME_UUID = Uuid::FromString("00009fc3-0000-1000-8000-00805F9B34FB");
Uuid GTBS_CALL_CONTROL_POINT_OPS = Uuid::FromString("00009fbf-0000-1000-8000-00805F9B34FB");
Uuid GTBS_BEARER_TECHNOLOGY = Uuid::FromString("00009fb1-0000-1000-8000-00805F9B34FB");
Uuid GTBS_BEARER_UCI = Uuid::FromString("00009fb2-0000-1000-8000-00805F9B34FB");
Uuid GTBS_BEARER_URI_SCHEMES = Uuid::FromString("00009fb3-0000-1000-8000-00805F9B34FB");
Uuid GTBS_SIGNAL_STRENGTH = Uuid::FromString("00009fb4-0000-1000-8000-00805F9B34FB");
Uuid GTBS_SIGNAL_STRENGTH_REPORTINTERVAL = Uuid::FromString("00009fb5-0000-1000-8000-00805F9B34FB");
Uuid GTBS_BEARER_LIST_CURRENT_CALLS = Uuid::FromString("00009fb6-0000-1000-8000-00805F9B34FB");
Uuid GTBS_CALL_STATUS_FLAGS = Uuid::FromString("00009fb7-0000-1000-8000-00805F9B34FB");
Uuid GTBS_INCOMINGCALL_TARGET_URI = Uuid::FromString("00009fb8-0000-1000-8000-00805F9B34FB");
Uuid GTBS_CALL_TERMINATION_REASON = Uuid::FromString("00009fba-0000-1000-8000-00805F9B34FB");
Uuid GTBS_INCOMING_CALL = Uuid::FromString("00009fbb-0000-1000-8000-00805F9B34FB");
Uuid GTBS_CALL_FRIENDLY_NAME = Uuid::FromString("00009fbc-0000-1000-8000-00805F9B34FB");

Uuid GTBS_CONTENT_CONTROLID = Uuid::FromString("00009fbd-0000-1000-8000-00805F9B34FB");
Uuid GTBS_DESCRIPTOR_UUID = Uuid::FromString("00002902-0000-1000-8000-00805f9b34fb");

//global varibale
CcsControlServiceInfo_t ccsControlServiceInfo;
tCCS_CALL_STATE CallStateInfo;
std::vector<tCCS_CALL_STATE> CallStatelist;
std::vector<tCCS_BEARER_LIST_CURRENT_CALLS> BlccInfolist;
tCCS_CALL_CONTROL_POINT CallControllerOps;
tCCS_BEARER_LIST_CURRENT_CALLS BlccInfo;
tCCS_BEARER_PROVIDER_INFO  BearerProviderInfo;
tCCS_CONTENT_CONTROL_ID CcidInfo;
tCCS_STATUS_FLAGS StatusFlags;

void BTCcCback(tBTA_GATTS_EVT event, tBTA_GATTS* param);

typedef base::Callback<void(uint8_t status, int server_if,
                             std::vector<btgatt_db_element_t> service)>
                            OnGtbsServiceAdded;

static void OnGtbsServiceAddedCb(uint8_t status, int serverIf,
                              std::vector<btgatt_db_element_t> service);

class CallControllerDevices {
 private:
   CallActiveDevice activeDevice;
   //int max_connection;
 public:
  bool Add(CallControllerDeviceList device) {
    if (devices.size() == MAX_CCS_CONNECTION) {
      return false;
    }
    if (FindByAddress(device.peer_bda) != nullptr) return false;
      device.DeviceStateHandlerPointer[CCS_DISCONNECTED] = DeviceStateDisconnectedHandler;
      device.DeviceStateHandlerPointer[CCS_CONNECTED] = DeviceStateConnectionHandler;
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

  CallControllerDeviceList* FindByAddress(const RawAddress& address) {
    auto iter = std::find_if(devices.begin(), devices.end(),
                             [&address](const CallControllerDeviceList& device) {
                               return device.peer_bda == address;
                             });

    return (iter == devices.end()) ? nullptr : &(*iter);
  }

  CallControllerDeviceList* FindByConnId(uint16_t conn_id) {
    auto iter = std::find_if(devices.begin(), devices.end(),
                             [&conn_id](const CallControllerDeviceList& device) {
                               return device.conn_id == conn_id;
                             });

    return (iter == devices.end()) ? nullptr : &(*iter);
  }

  size_t size() { return (devices.size()); }

  std::vector<CallControllerDeviceList> GetRemoteDevices() {
    return devices;
  }
  std::vector<CallControllerDeviceList> FindNotifyDevices(uint16_t handle) {
    std::vector<CallControllerDeviceList> notify_devices;
    for (size_t it = 0; it != devices.size(); it++){
      if(ccsControlServiceInfo.call_state_handle == handle &&
        devices[it].call_state_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.bearer_provider_name_handle == handle &&
        devices[it].bearer_provider_name_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.call_control_point_handle == handle &&
        devices[it].call_control_point_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.bearer_technology_handle == handle &&
        devices[it].bearer_technology_changed_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.bearer_signal_strength_handle == handle &&
        devices[it].bearer_signal_strength_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.bearer_uri_schemes_supported_handle == handle &&
        devices[it].bearer_uri_schemes_supported_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.bearer_list_currentcalls_handle == handle &&
        devices[it].bearer_current_calls_list_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.incoming_call_target_beareruri_handle == handle &&
        devices[it].incoming_call_target_URI_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.call_status_flags_handle == handle &&
        devices[it].status_flags_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.incoming_call_handle == handle &&
        devices[it].incoming_call_state_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.call_friendly_name_handle == handle &&
        devices[it].call_friendly_name_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.call_termination_reason_handle == handle &&
        devices[it].call_termination_reason_notify) {
        notify_devices.push_back(devices[it]);
      } else if(ccsControlServiceInfo.bearer_uci_handle == handle &&
        devices[it].bearer_uci_notify) {
        notify_devices.push_back(devices[it]);
      }
    }
    return notify_devices;
  }
  void AddSetActiveDevice(tCCS_SET_ACTIVE_DEVICE *device) {
    if (device->set_id == activeDevice.set_id) {
      activeDevice.address.push_back(device->address);
    } else {
      activeDevice.address.clear();
      activeDevice.set_id = device->set_id;
      activeDevice.address.push_back(device->address);
    }
  }

  bool FindActiveDevice(CallControllerDeviceList *remoteDevice) {
    bool flag = false;
    for (auto& it : activeDevice.address) {
      if(remoteDevice->peer_bda == it) {
        flag = true;
        break;
      }
    }
    return flag;
  }

  std::vector<CallControllerDeviceList> devices;

};


class CallControllerImpl : public CallController {
  bluetooth::call_control::CallControllerCallbacks* callbacks;
  Uuid app_uuid;
  int max_clients;
  bool inband_ring_support;

  public:
     CallControllerDevices remoteDevices;
     virtual ~CallControllerImpl() = default;


  CallControllerImpl(bluetooth::call_control::CallControllerCallbacks* callback,
              Uuid uuid, int max_ccs_clients, bool inband_ringing_enabled)
        :callbacks(callback),
     app_uuid(uuid),
     max_clients(max_ccs_clients),
     inband_ring_support(inband_ringing_enabled)  {
    // HandleCcsEvent(CCS_INIT_EVENT, &app_uuid);
    LOG(INFO) << "max_clients" << max_clients;
     if (inband_ring_support ) {
       StatusFlags.supported_flags =  (StatusFlags.supported_flags & 0xFE) | 1;
     } else {
       StatusFlags.supported_flags =0;
     }
     LOG(INFO) << "CallControllerImpl gatts app register";
     BTA_GATTS_AppRegister(app_uuid, BTCcCback, true);

  }

 void Disconnect(const RawAddress& bd_addr) {
    LOG(INFO) << __func__;
    tCCS_CONNECTION_CLOSE ConnectClosingOp;
    ConnectClosingOp.addr = bd_addr;
    HandleCcsEvent(CCS_CONNECTION_CLOSE_EVENT, &ConnectClosingOp);
 }

  void SetActiveDevice(const RawAddress& address, int setId) {
    LOG(INFO) << __func__ ;
    tCCS_SET_ACTIVE_DEVICE SetActiveDeviceOp;
    SetActiveDeviceOp.set_id = setId;
    SetActiveDeviceOp.address = address;
    HandleCcsEvent(CCS_ACTIVE_DEVICE_UPDATE, &SetActiveDeviceOp);
  }

  void CallState(int index, int state, int flags) {
    LOG(INFO) << __func__ << " state: " << state;
    tCCS_CALL_STATE CallStateOp;
    CallStateOp.state = state;
    CallStateOp.index = index;
    CallStateOp.flags = flags;
    CallStatelist.push_back(CallStateOp);
    HandleCcsEvent(CCS_CALL_STATE_UPDATE, &CallStatelist);
  }


 void BearerInfoName(uint8_t* name) {
   LOG(INFO) << __func__;
   tCCS_BEARER_PROVIDER_INFO BearerProviderOp;
   BearerProviderOp.name = name;

   HandleCcsEvent(CCS_BEARER_NAME_UPDATE, &BearerProviderOp);
 }

 void updateBearerTechnology(int tech_type) {
   LOG(INFO) << __func__;
   tCCS_BEARER_PROVIDER_INFO BearerProviderOp;
   BearerProviderOp.technology_type = tech_type;

   HandleCcsEvent(CCS_BEARER_TECHNOLOGY_UPDATE, &BearerProviderOp);
 }
 void updateBearerSignalStrength(int signal) {
   LOG(INFO) << __func__;
   tCCS_BEARER_PROVIDER_INFO BearerProviderOp;
   BearerProviderOp.signal = signal;
   HandleCcsEvent(CCS_BEARER_SIGNAL_STRENGTH_UPDATE, &BearerProviderOp);
 }

 void updateStatusFlags(uint8_t status_flag) {
   LOG(INFO) << __func__;
   tCCS_STATUS_FLAGS StatusFlagsOp;
   StatusFlagsOp.supported_flags = status_flag;
   HandleCcsEvent(CCS_STATUS_FLAGS_UPDATE, &StatusFlagsOp);
 }

 void CallControlOptionalOpSUpported(int feature) {
   LOG(INFO) << __func__;
   tCCS_STATUS_FLAGS CallStatusFlags;
   CallStatusFlags.supported_flags = feature;
 }

 void updateSupportedBearerList(uint8_t* list) {
   LOG(INFO) << __func__;
   tCCS_BEARER_PROVIDER_INFO BearerProviderOp;
   BearerProviderOp.bearer_schemes_list = list;
 }

 void IncomingCallTargetUri(int index, char* uri) {

    LOG(INFO) << __func__;
    if(BlccInfo.call_index )
    BlccInfo.call_uri = uri;
    BlccInfo.call_index = index;

 }
 void ContentControlId(uint32_t ccid) {
    LOG(INFO) << __func__;
    tCCS_CONTENT_CONTROL_ID ContentControlIdOp;
    ContentControlIdOp.ccid = ccid;
    HandleCcsEvent(CCS_CCID_UPDATE, &ContentControlIdOp);
 }

 void callControlResponse(uint8_t op, uint8_t index, uint32_t status) {
   LOG(INFO) << __func__;
   tCCS_CALL_CONTROL_RESPONSE CallControlResponse;
   CallControlResponse.index = index;
   CallControlResponse.opcode = op;
   CallControlResponse.response_status = status;
   HandleCcsEvent(CCS_CALL_CONTROL_RESPONSE, &CallControlResponse);

}

 void ConnectionStateCallback(uint8_t state,  const RawAddress&  address) {
    LOG(INFO) << __func__ << "   bta";
    callbacks->ConnectionStateCallback(state, address);
 }

 void CallControlPointChange(uint8_t op, uint8_t index, char * uri, const RawAddress&  address) {
     LOG(INFO) << __func__ << "   bta";
     callbacks->CallControlCallback(op,index, uri, address);
 }

};

void CallController::CleanUp() {
  HandleCcsEvent(CCS_CLEANUP_EVENT, NULL);
  delete cc_instance;
  cc_instance = nullptr;
 }

CallController* CallController::Get() {
  CHECK(cc_instance);
  return cc_instance;
}

void  CallController::Initialize(bluetooth::call_control::CallControllerCallbacks* callbacks,
                        Uuid uuid, int max_ccs_clients, bool inband_ringing_enabled) {
  if (cc_instance) {
  LOG(ERROR) << "Already initialized!";
  } else {
     cc_instance = new CallControllerImpl(callbacks, uuid, max_ccs_clients, inband_ringing_enabled);
  }
}

bool CallController::isCcServiceRunnig() { return cc_instance; }

static std::vector<btgatt_db_element_t> CcAddService(int server_if) {

  std::vector<btgatt_db_element_t> ccs_services;
  //service
  btgatt_db_element_t service;
  service.uuid = CALL_CONTROL_SERVER_UUID;//bluetooth::Uuid::GetRandom();
  service.type = BTGATT_DB_PRIMARY_SERVICE;
  ccs_services.push_back(service);
  ccsControlServiceInfo.ccs_service_uuid = service.uuid;

  //bearer name char
  btgatt_db_element_t bearer_provider_name_char;
  bearer_provider_name_char.uuid = GTBS_CALL_BEARER_NAME_UUID;
  bearer_provider_name_char.type = BTGATT_DB_CHARACTERISTIC;
  bearer_provider_name_char.properties = 18; //read 0x2 + notify 0x10
  bearer_provider_name_char.permissions = 0x1; //read 0x01
  ccs_services.push_back(bearer_provider_name_char);
  ccsControlServiceInfo.bearer_provider_name_uuid = bearer_provider_name_char.uuid;

  //1st desc
  btgatt_db_element_t desc1;
  desc1.uuid = GTBS_DESCRIPTOR_UUID;
  desc1.type = BTGATT_DB_DESCRIPTOR;
  desc1.permissions = 17;
  ccs_services.push_back(desc1);

  btgatt_db_element_t bearer_technology_char;
  bearer_technology_char.uuid = GTBS_BEARER_TECHNOLOGY;
  bearer_technology_char.type = BTGATT_DB_CHARACTERISTIC;
  bearer_technology_char.properties = 18; //read 0x2 + notify 0x10
  bearer_technology_char.permissions = 0x1; //read 0x01
  ccs_services.push_back(bearer_technology_char);
  ccsControlServiceInfo.bearer_technology_uuid = bearer_technology_char.uuid;


  //2nd desc
  btgatt_db_element_t desc2;
  desc2.uuid = GTBS_DESCRIPTOR_UUID;
  desc2.type = BTGATT_DB_DESCRIPTOR;
  desc2.permissions = 17;
  ccs_services.push_back(desc2);

 btgatt_db_element_t gtbs_cc_optional_opcode_char;
 gtbs_cc_optional_opcode_char.uuid = GTBS_CALL_CONTROL_POINT_OPTIONAL_OPS;
 gtbs_cc_optional_opcode_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_cc_optional_opcode_char.properties = 0x2; //read 0x2
 gtbs_cc_optional_opcode_char.permissions = 0x1; //read 0x01
 ccs_services.push_back(gtbs_cc_optional_opcode_char);
 ccsControlServiceInfo.call_control_point_opcode_supported_uuid = gtbs_cc_optional_opcode_char.uuid;

 //3rd desc
  btgatt_db_element_t desc3;
  desc3.uuid = GTBS_DESCRIPTOR_UUID;
  desc3.type = BTGATT_DB_DESCRIPTOR;
  desc3.permissions = 17;
  ccs_services.push_back(desc3);

  btgatt_db_element_t gtbs_call_state_char;
  gtbs_call_state_char.uuid = GTBS_CALL_STATE_UUID;
  gtbs_call_state_char.type = BTGATT_DB_CHARACTERISTIC;
  gtbs_call_state_char.properties = 0x12;
  gtbs_call_state_char.permissions = 0x1; //read 0x01
  ccs_services.push_back(gtbs_call_state_char);
  ccsControlServiceInfo.call_state_uuid = gtbs_call_state_char.uuid;

 //4th desc
  btgatt_db_element_t desc4;
  desc4.uuid = GTBS_DESCRIPTOR_UUID;
  desc4.type = BTGATT_DB_DESCRIPTOR;
  desc4.permissions = 17;
  ccs_services.push_back(desc4);

 btgatt_db_element_t gtbs_call_control_ops_char;
 gtbs_call_control_ops_char.uuid = GTBS_CALL_CONTROL_POINT_OPS;
 gtbs_call_control_ops_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_call_control_ops_char.properties = 0x18; //write + notify
 gtbs_call_control_ops_char.permissions = 0x10; //write 0x10
 ccs_services.push_back(gtbs_call_control_ops_char);
 ccsControlServiceInfo.call_control_point_uuid = gtbs_call_control_ops_char.uuid;

 btgatt_db_element_t desc5;
 desc5.uuid = GTBS_DESCRIPTOR_UUID;
 desc5.type = BTGATT_DB_DESCRIPTOR;
 desc5.permissions = 17;
 ccs_services.push_back(desc5);

 btgatt_db_element_t gtbs_bearer_uci_char;
 gtbs_bearer_uci_char.uuid = GTBS_BEARER_UCI;
 gtbs_bearer_uci_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_bearer_uci_char.properties = 0x2;
 gtbs_bearer_uci_char.permissions = 0x01; //read 0x01
 ccs_services.push_back(gtbs_bearer_uci_char);
 ccsControlServiceInfo.bearer_uci_uuid= gtbs_bearer_uci_char.uuid;

 btgatt_db_element_t desc6;
 desc6.uuid = GTBS_DESCRIPTOR_UUID;
 desc6.type = BTGATT_DB_DESCRIPTOR;
 desc6.permissions = 17;
 ccs_services.push_back(desc6);

 btgatt_db_element_t gtbs_bearer_URI_schemes_char;
 gtbs_bearer_URI_schemes_char.uuid = GTBS_BEARER_URI_SCHEMES;
 gtbs_bearer_URI_schemes_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_bearer_URI_schemes_char.properties = 0x12;
 gtbs_bearer_URI_schemes_char.permissions = 0x01;

 ccs_services.push_back(gtbs_bearer_URI_schemes_char);
 ccsControlServiceInfo.bearer_uri_schemes_supported_uuid = gtbs_bearer_URI_schemes_char.uuid;

 btgatt_db_element_t desc7;
 desc7.uuid = GTBS_DESCRIPTOR_UUID;
 desc7.type = BTGATT_DB_DESCRIPTOR;
 desc7.permissions = 17;
 ccs_services.push_back(desc7);

 btgatt_db_element_t gtbs_signal_strength_char;
 gtbs_signal_strength_char.uuid = GTBS_SIGNAL_STRENGTH;
 gtbs_signal_strength_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_signal_strength_char.properties = 0x12;
 gtbs_signal_strength_char.permissions = 0x01;

 ccs_services.push_back(gtbs_signal_strength_char);
 ccsControlServiceInfo.bearer_signal_strength_uuid = gtbs_signal_strength_char.uuid;

 btgatt_db_element_t desc8;
 desc8.uuid = GTBS_DESCRIPTOR_UUID;
 desc8.type = BTGATT_DB_DESCRIPTOR;
 desc8.permissions = 17;
 ccs_services.push_back(desc8);

 btgatt_db_element_t gtbs_signal_strength_report_interval_char;
 gtbs_signal_strength_report_interval_char.uuid = GTBS_SIGNAL_STRENGTH_REPORTINTERVAL;
 gtbs_signal_strength_report_interval_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_signal_strength_report_interval_char.properties =  0x0A; //write 0x8+ read 0x2
 gtbs_signal_strength_report_interval_char.permissions = 0x11;
 ccs_services.push_back(gtbs_signal_strength_report_interval_char);
 ccsControlServiceInfo.bearer_signal_strength_report_interval_uuid = gtbs_signal_strength_report_interval_char.uuid;

 btgatt_db_element_t desc9;
 desc9.uuid = GTBS_DESCRIPTOR_UUID;
 desc9.type = BTGATT_DB_DESCRIPTOR;
 desc9.permissions = 17;
 ccs_services.push_back(desc9);

 btgatt_db_element_t gtbs_list_current_calls_char;
 gtbs_list_current_calls_char.uuid = GTBS_BEARER_LIST_CURRENT_CALLS;
 gtbs_list_current_calls_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_list_current_calls_char.properties = 0x12;
 gtbs_list_current_calls_char.permissions = 0x01;
 ccs_services.push_back(gtbs_list_current_calls_char);
 ccsControlServiceInfo.bearer_list_currentcalls_uuid = gtbs_list_current_calls_char.uuid;

 btgatt_db_element_t desc10;
 desc10.uuid = GTBS_DESCRIPTOR_UUID;
 desc10.type = BTGATT_DB_DESCRIPTOR;
 desc10.permissions = 17;
 ccs_services.push_back(desc10);


 btgatt_db_element_t gtbs_call_status_flags_char;
 gtbs_call_status_flags_char.uuid = GTBS_CALL_STATUS_FLAGS;
 gtbs_call_status_flags_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_call_status_flags_char.properties = 0x12;
 gtbs_call_status_flags_char.permissions = 0x01;
 ccs_services.push_back(gtbs_call_status_flags_char);
 ccsControlServiceInfo.call_status_flags_uuid = gtbs_call_status_flags_char.uuid;

 btgatt_db_element_t desc11;
 desc11.uuid = GTBS_DESCRIPTOR_UUID;
 desc11.type = BTGATT_DB_DESCRIPTOR;
 desc11.permissions = 17;
 ccs_services.push_back(desc11);

 btgatt_db_element_t gtbs_incomingcall_target_bearer_URI_char;
 gtbs_incomingcall_target_bearer_URI_char.uuid = GTBS_INCOMINGCALL_TARGET_URI;
 gtbs_incomingcall_target_bearer_URI_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_incomingcall_target_bearer_URI_char.properties = 0x12;
 gtbs_incomingcall_target_bearer_URI_char.permissions = 0x01;
 ccs_services.push_back(gtbs_incomingcall_target_bearer_URI_char);
 ccsControlServiceInfo.incoming_call_target_beareruri_uuid = gtbs_incomingcall_target_bearer_URI_char.uuid;

 btgatt_db_element_t desc12;
 desc12.uuid = GTBS_DESCRIPTOR_UUID;
 desc12.type = BTGATT_DB_DESCRIPTOR;
 desc12.permissions = 17;
 ccs_services.push_back(desc12);

  btgatt_db_element_t gtbs_incomingcall_char;
 gtbs_incomingcall_char.uuid = GTBS_INCOMING_CALL;
 gtbs_incomingcall_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_incomingcall_char.properties = 0x12; // read + notify
 gtbs_incomingcall_char.permissions = 0x1; //read
 ccs_services.push_back(gtbs_incomingcall_char);
 ccsControlServiceInfo.incoming_call_uuid = gtbs_incomingcall_char.uuid;


 btgatt_db_element_t desc13;
 desc13.uuid = GTBS_DESCRIPTOR_UUID;
 desc13.type = BTGATT_DB_DESCRIPTOR;
 desc13.permissions = 17;
 ccs_services.push_back(desc13);


 btgatt_db_element_t gtbs_call_termination_reason_char;
 gtbs_call_termination_reason_char.uuid = GTBS_CALL_TERMINATION_REASON;
 gtbs_call_termination_reason_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_call_termination_reason_char.properties = 0x12;
 gtbs_call_termination_reason_char.permissions = 0x1; //read 0x01
 ccs_services.push_back(gtbs_call_termination_reason_char);
 ccsControlServiceInfo.call_termination_reason_uuid = gtbs_call_termination_reason_char.uuid;


 btgatt_db_element_t desc14;
 desc14.uuid = GTBS_DESCRIPTOR_UUID;
 desc14.type = BTGATT_DB_DESCRIPTOR;
 desc14.permissions = 17;
 ccs_services.push_back(desc14);

 btgatt_db_element_t gtbs_call_friendly_name_char;
 gtbs_call_friendly_name_char.uuid = GTBS_CALL_FRIENDLY_NAME;
 gtbs_call_friendly_name_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_call_friendly_name_char.properties = 0x12;
 gtbs_call_friendly_name_char.permissions = 0x1;
 ccs_services.push_back(gtbs_call_friendly_name_char);
 ccsControlServiceInfo.call_friendly_name_uuid = gtbs_call_friendly_name_char.uuid;


 btgatt_db_element_t desc15;
 desc15.uuid = GTBS_DESCRIPTOR_UUID;
 desc15.type = BTGATT_DB_DESCRIPTOR;
 desc15.permissions = 17;
 ccs_services.push_back(desc15);

 btgatt_db_element_t gtbs_ccid_char;
 gtbs_ccid_char.uuid = GTBS_CONTENT_CONTROLID;
 gtbs_ccid_char.type = BTGATT_DB_CHARACTERISTIC;
 gtbs_ccid_char.properties = 0x12; // read 0x2
 gtbs_ccid_char.permissions = 0x1; //read 0x01
 ccs_services.push_back(gtbs_ccid_char);
 ccsControlServiceInfo.gtbs_ccid_uuid = gtbs_ccid_char.uuid;

 btgatt_db_element_t desc16;
 desc16.uuid = GTBS_DESCRIPTOR_UUID;
 desc16.type = BTGATT_DB_DESCRIPTOR;
 desc16.permissions = 17;
 ccs_services.push_back(desc16);

 return ccs_services;

}

static void OnGtbsServiceAddedCb(uint8_t status, int serverIf,
                                std::vector<btgatt_db_element_t> service) {

  if (service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GATT_SERVER) ||
      service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GAP_SERVER)) {
    LOG(INFO) << "%s: Attempt to register restricted service"<< __func__;
    return;
  }

   for(int i=0; i< (int)service.size(); i++) {

    if (service[i].uuid == CALL_CONTROL_SERVER_UUID) {
      LOG(INFO) << __func__ << " GTBS service added attr handle " << service[i].attribute_handle;
    } else if(service[i].uuid ==  GTBS_CALL_BEARER_NAME_UUID) {
      ccsControlServiceInfo.bearer_provider_name_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.bearer_provider_name_desc  = service[i].attribute_handle;
      LOG(INFO) << __func__ << " bearer_provider_name_desc " <<
      ccsControlServiceInfo.bearer_provider_name_desc;
    } else if(service[i].uuid == GTBS_BEARER_TECHNOLOGY) {
      ccsControlServiceInfo.bearer_technology_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.bearer_technology_desc = service[i].attribute_handle;
      LOG(INFO) << __func__ << " bearer_technology_desc " <<
      ccsControlServiceInfo.bearer_technology_desc;
    } else if(service[i].uuid == GTBS_CALL_CONTROL_POINT_OPTIONAL_OPS) {
      ccsControlServiceInfo.call_control_point_opcode_supported_handle =
          service[i++].attribute_handle;
      LOG(INFO) << __func__ << " call_control_point_opcode_supported_handle register" <<
           ccsControlServiceInfo.call_control_point_opcode_supported_handle;
      ccsControlServiceInfo.call_control_point_opcode_supported_desc =
          service[i].attribute_handle;
      LOG(INFO) << __func__ << " call_control_point_opcode_supported_desc" <<
          ccsControlServiceInfo.call_control_point_opcode_supported_desc;
    }else if (service[i].uuid == GTBS_CALL_STATE_UUID) {

      ccsControlServiceInfo.call_state_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.call_state_desc = service[i].attribute_handle;
      LOG(INFO) << __func__ << " call_state_handle" <<
      ccsControlServiceInfo.call_state_handle;
      LOG(INFO) << __func__ << " call_state_handle desc" <<
      ccsControlServiceInfo.call_state_desc;
    } else if(service[i].uuid == GTBS_CALL_CONTROL_POINT_OPS) {
      ccsControlServiceInfo.call_control_point_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.call_control_point_desc =  service[i].attribute_handle;
       LOG(INFO) << __func__ << " call_control_point_handle" <<
      ccsControlServiceInfo.call_control_point_handle;
      LOG(INFO) << __func__ << " call_control_point_desc" <<
      ccsControlServiceInfo.call_control_point_desc;

    } else if(service[i].uuid == GTBS_BEARER_UCI)  {
      ccsControlServiceInfo.bearer_uci_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.bearer_uci_desc = service[i].attribute_handle;
       LOG(INFO) << __func__ << " bearer_uci_handle" <<
      ccsControlServiceInfo.bearer_uci_handle;
      LOG(INFO) << __func__ << " bearer_uci_desc" <<
      ccsControlServiceInfo.bearer_uci_desc;

    } else if(service[i].uuid == GTBS_BEARER_URI_SCHEMES)  {
      ccsControlServiceInfo.bearer_uri_schemes_supported_handle =
           service[i++].attribute_handle;
      ccsControlServiceInfo.bearer_uri_schemes_supported_desc =
           service[i].attribute_handle;
      LOG(INFO) << __func__ << " bearer_uri_schemes_supported_handle" <<
        ccsControlServiceInfo.bearer_uri_schemes_supported_handle;
      LOG(INFO) << __func__ << " bearer_uri_schemes_supported_desc" <<
       ccsControlServiceInfo.bearer_uri_schemes_supported_desc;

    } else if(service[i].uuid == GTBS_SIGNAL_STRENGTH)  {
      ccsControlServiceInfo.bearer_signal_strength_handle =
           service[i++].attribute_handle;
      ccsControlServiceInfo.bearer_signal_strength_desc =
           service[i].attribute_handle;
      LOG(INFO) << __func__ << " bearer_signal_strength_handle" <<
        ccsControlServiceInfo.bearer_signal_strength_handle;
      LOG(INFO) << __func__ << " bearer_signal_strength_desc" <<
         ccsControlServiceInfo.bearer_signal_strength_desc;

    } else if(service[i].uuid == GTBS_SIGNAL_STRENGTH_REPORTINTERVAL)  {

      ccsControlServiceInfo.bearer_signal_strength_report_interval_handle =
              service[i++].attribute_handle;
      ccsControlServiceInfo.bearer_signal_strength_report_interval_desc =
              service[i].attribute_handle;
      LOG(INFO) << __func__ << " bearer_signal_strength_report_interval_handle" <<
           ccsControlServiceInfo.bearer_signal_strength_report_interval_handle;
      LOG(INFO) << __func__ << " bearer_signal_strength_report_interval_desc" <<
           ccsControlServiceInfo.bearer_signal_strength_report_interval_desc;
    } else if(service[i].uuid == GTBS_BEARER_LIST_CURRENT_CALLS)  {
      ccsControlServiceInfo.bearer_list_currentcalls_handle =
            service[i++].attribute_handle;
      ccsControlServiceInfo.bearer_list_currentcalls_desc =
            service[i].attribute_handle;
      LOG(INFO) << __func__ << " bearer_list_currentcalls_handle" <<
           ccsControlServiceInfo.bearer_list_currentcalls_handle;
      LOG(INFO) << __func__ << " bearer_list_currentcalls_desc" <<
           ccsControlServiceInfo.bearer_list_currentcalls_desc;

    } else if(service[i].uuid == GTBS_CALL_STATUS_FLAGS)  {
      ccsControlServiceInfo.call_status_flags_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.call_status_flags_desc = service[i].attribute_handle;
      LOG(INFO) << __func__ << " call_status_flags_handle" <<
           ccsControlServiceInfo.call_status_flags_handle;
      LOG(INFO) << __func__ << " call_status_flags_desc" <<
           ccsControlServiceInfo.call_status_flags_desc;

    } else if(service[i].uuid == GTBS_INCOMINGCALL_TARGET_URI)  {
      ccsControlServiceInfo.incoming_call_target_beareruri_handle =
           service[i++].attribute_handle;
      ccsControlServiceInfo.incoming_call_target_bearerURI_desc =
           service[i].attribute_handle;
      LOG(INFO) << __func__ << " incoming_call_target_beareruri_handle" <<
           ccsControlServiceInfo.incoming_call_target_beareruri_handle;
      LOG(INFO) << __func__ << " incoming_call_target_bearerURI_desc" <<
           ccsControlServiceInfo.incoming_call_target_bearerURI_desc;
    } else if(service[i].uuid == GTBS_INCOMING_CALL)  {
      ccsControlServiceInfo.incoming_call_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.incoming_call_desc = service[i].attribute_handle;
      LOG(INFO) << __func__ << " incoming_call_handle" <<
           ccsControlServiceInfo.incoming_call_handle;
      LOG(INFO) << __func__ << " incoming_call_desc" <<
           ccsControlServiceInfo.incoming_call_desc;
    } else if(service[i].uuid == GTBS_CONTENT_CONTROLID)  {
      ccsControlServiceInfo.ccid_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.ccid_desc = service[i].attribute_handle;
      LOG(INFO) << __func__ << " ccid_handle" << ccsControlServiceInfo.ccid_handle;
      LOG(INFO) << __func__ << " ccid_desc" << ccsControlServiceInfo.ccid_desc;
    } else if(service[i].uuid == GTBS_CALL_TERMINATION_REASON)  {
      ccsControlServiceInfo.call_termination_reason_handle =
           service[i++].attribute_handle;
      ccsControlServiceInfo.call_termination_reason_desc =
           service[i].attribute_handle;
      LOG(INFO) << __func__ << " call_termination_reason_handle" <<
           ccsControlServiceInfo.call_termination_reason_handle;
      LOG(INFO) << __func__ << " call_termination_reason_desc" <<
           ccsControlServiceInfo.call_termination_reason_desc;
    } else if(service[i].uuid == GTBS_CALL_FRIENDLY_NAME)  {
      ccsControlServiceInfo.call_friendly_name_handle = service[i++].attribute_handle;
      ccsControlServiceInfo.call_friendly_name_desc = service[i].attribute_handle;
      LOG(INFO) << __func__ << " call_friendly_name_handle" <<
           ccsControlServiceInfo.call_friendly_name_handle;
      LOG(INFO) << __func__ << " call_friendly_name_desc" <<
           ccsControlServiceInfo.call_friendly_name_desc;
    }
  }
}


void HandleCcsEvent(uint32_t event, void* param) {
  LOG(INFO) << __func__ << "   Call control handle" << " event: " << event;
  tBTA_GATTS* p_data = NULL;
  tcc_resp_t *rsp = (tcc_resp_t *)malloc(sizeof(tcc_resp_t));
  if (rsp == NULL) {
  LOG(INFO) << __func__ << " ccs handle return rsp not allocated ";
  return;
  }
  uint8_t status = BT_STATUS_SUCCESS;
  rsp->event = CCS_NONE_EVENT;
  switch (event) {

    case CCS_INIT_EVENT:
    {
      Uuid aap_uuid = bluetooth::Uuid::GetRandom();
    //  callstate.State = CCS_STATE_IDLE;

      //adding app with random uuid
      BTA_GATTS_AppRegister(aap_uuid, BTCcCback, true);

      break;
    }

    case CCS_CLEANUP_EVENT:
    {
      //unregister APP
      BTA_GATTS_AppDeregister(ccsControlServiceInfo.server_if);
      break;
    }
    case BTA_GATTS_REG_EVT:
    {
       p_data = (tBTA_GATTS*)param;
       if (p_data->reg_oper.status == BT_STATUS_SUCCESS) {
           ccsControlServiceInfo.server_if = p_data->reg_oper.server_if;
         std::vector<btgatt_db_element_t> service;
         service = CcAddService(ccsControlServiceInfo.server_if);
         if (service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GATT_SERVER) ||
                 service[0].uuid == Uuid::From16Bit(UUID_SERVCLASS_GAP_SERVER)) {
           LOG(INFO) << __func__ << "   service app register uuid is not valid";
           break;
         }
         LOG(INFO) << __func__ << "   service app register";
         BTA_GATTS_AddService(ccsControlServiceInfo.server_if, service, base::Bind(&OnGtbsServiceAddedCb));
       }
       break;
    }

    case BTA_GATTS_DEREG_EVT:
    {
      break;
    }

  case BTA_GATTS_CONF_EVT: {
      p_data = (tBTA_GATTS*)param;
         //<TBD> indication support is not required as per cc spec
      break;
    }

    case BTA_GATTS_CONGEST_EVT:
    {
      p_data = (tBTA_GATTS*)param;
      CallControllerDeviceList *remoteDevice;
      remoteDevice = cc_instance->remoteDevices.FindByConnId(p_data->congest.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << "   connection entry not found conn_id :"
          << p_data->congest.conn_id;
        break;
      }
     // rsp->ConngestionOp.status = p_data->req_data.status;
      rsp->remoteDevice = remoteDevice;
      rsp->oper.CongestionOp.congested = p_data->congest.congested;
      rsp->event = CCS_CONGESTION_UPDATE;
      break;
    }
    case BTA_GATTS_MTU_EVT: {
      p_data = (tBTA_GATTS*)param;

      CallControllerDeviceList *remoteDevice;
      remoteDevice = cc_instance->remoteDevices.FindByConnId(p_data->congest.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << "   connection entry not found conn_id :"
          << p_data->congest.conn_id;
        break;
      }
      rsp->event = CCS_MTU_UPDATE;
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
      CallControllerDeviceList remoteDevice;
    //memset(&remoteDevice, "\0", sizeof(remoteDevice));
      if(cc_instance->remoteDevices.FindByAddress(p_data->conn.remote_bda)) {
      LOG(INFO) << __func__ << "  remote devices already there is connected list";
        status = BT_STATUS_FAIL;
        return;
      }
      if(cc_instance->remoteDevices.Add(remoteDevice)) {
        LOG(INFO) << __func__ << "  remote device is not added : max connection reached";
        //<TBD> need to check disconnection required
        break;
      }
      remoteDevice.peer_bda = p_data->conn.remote_bda;
      remoteDevice.conn_id = p_data->conn.conn_id;
      remoteDevice.state = CCS_DISCONNECTED;

      LOG(INFO) << __func__ << "   remote devices connected conn_id: "<< remoteDevice.conn_id <<
         "bd_addr " << remoteDevice.peer_bda;

      rsp->event = CCS_CONNECTION;
      LOG(INFO) << __func__ << "   passing remote tocall state "<< rsp->event;

      rsp->remoteDevice = cc_instance->remoteDevices.FindByAddress(p_data->conn.remote_bda);
      break;
    }

    case BTA_GATTS_DISCONNECT_EVT: {
      LOG(INFO) << __func__ << "   remote devices disconnected";
      p_data = (tBTA_GATTS*)param;
      CallControllerDeviceList *remoteDevice;
      remoteDevice = cc_instance->remoteDevices.FindByConnId(p_data->conn_update.conn_id);
      if((!remoteDevice) ) {
        status = BT_STATUS_FAIL;
        break;
      }

      rsp->remoteDevice->peer_bda = remoteDevice->peer_bda;
      rsp->event = CCS_DISCONNECTION;
      rsp->remoteDevice = remoteDevice;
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
      CallControllerDeviceList *remoteDevice =
          cc_instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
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
          ccsControlServiceInfo.call_state_handle) {
        rsp_struct.attr_value.len = sizeof(CallStateInfo);
        *(tCCS_CALL_STATE *)rsp_struct.attr_value.value =  (tCCS_CALL_STATE)CallStateInfo;
        LOG(INFO) << __func__ << " CallStateInfo read";
      } else if(p_data->req_data.p_data->read_req.handle ==
           ccsControlServiceInfo.call_control_point_handle) {
        rsp_struct.attr_value.len = sizeof(tCCS_CALL_CONTROL_POINT);
        *(uint8_t *)rsp_struct.attr_value.value = (uint8_t)CallControllerOps.supported_flags;
        LOG(INFO) << __func__ << " callcontrol_point_opcode_supported_handle read";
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
      rsp->event = CCS_READ_RSP;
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
       CallControllerDeviceList *remoteDevice =
          cc_instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " device not found ignore write";
        status = BT_STATUS_FAIL;
        break;
      }
      uint16_t data = 0x00;
      if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.call_state_desc) {
        LOG(INFO) << __func__ << " call_state_desc read";
        data = remoteDevice->call_state_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.call_control_point_desc) {
        LOG(INFO) << __func__ << " callcontrol_point_desc read";
        data = remoteDevice->call_control_point_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.bearer_provider_name_desc) {
        LOG(INFO) << __func__ << " bearer_provider_name_desc read";
        data = remoteDevice->bearer_provider_name_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.bearer_signal_strength_desc) {
        LOG(INFO) << __func__ << " bearer_signal_strength desc read";
        data = remoteDevice->bearer_signal_strength_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.bearer_list_currentcalls_desc) {
        LOG(INFO) << __func__ << " bearer_list_currentcall read";
        data = remoteDevice->bearer_current_calls_list_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.bearer_technology_desc) {
        LOG(INFO) << __func__ << " bearer_technology_desc read";
        data = remoteDevice->bearer_technology_changed_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.bearer_uci_desc) {
        LOG(INFO) << __func__ << " bearer_uci_desc read";
        data = remoteDevice->bearer_uci_notify;
      } else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.bearer_uri_schemes_supported_desc) {
        LOG(INFO) << __func__ << " bearer_uri_schemes_supported_desc read";
        data = remoteDevice->bearer_uri_schemes_supported_notify;
      }  else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.call_friendly_name_desc) {
        LOG(INFO) << __func__ << " call_friendly_name_desc read";
        data = remoteDevice->call_friendly_name_notify;
      }  else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.call_control_point_opcode_supported_desc) {
        LOG(INFO) << __func__ << " call_control_point_opcode_supported_desc read";
        data = remoteDevice->call_control_point_opcode_supported_notify;
      }  else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.call_termination_reason_desc) {
        LOG(INFO) << __func__ << " call_termination_reason_desc read";
        data = remoteDevice->call_termination_reason_notify;
      }  else if(p_data->req_data.p_data->read_req.handle ==
          ccsControlServiceInfo.bearer_signal_strength_report_interval_desc) {
        LOG(INFO) << __func__ << " bearer_signal_strength_report_interval_desc read";
        data = remoteDevice->bearer_signal_strength_report_interval_notify;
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
      //cc response
      rsp->oper.ReadDescOp.desc_handle = p_data->req_data.p_data->read_req.handle;
      rsp->oper.ReadDescOp.trans_id = p_data->req_data.trans_id;
      rsp->oper.ReadDescOp.status = BT_STATUS_SUCCESS;
      rsp->remoteDevice = remoteDevice;
      rsp->event = CCS_DESCRIPTOR_READ_RSP;
      break;
    }

    case BTA_GATTS_WRITE_CHARACTERISTIC_EVT: {

      p_data = (tBTA_GATTS*)param;
        const auto& req = p_data->req_data.p_data->write_req;
      LOG(INFO) << __func__ << "   write characteristics len :" << req.len << "value "<< req.value[0];
      CallControllerDeviceList *remoteDevice =
          cc_instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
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
        rsp->event = CCS_WRITE_RSP;
      }
      break;
    }

    case BTA_GATTS_WRITE_DESCRIPTOR_EVT: {

      p_data = (tBTA_GATTS* )param;
      uint16_t handle = 0;
      uint16_t req_value = 0;
      const auto& req = p_data->req_data.p_data->write_req;
      CallControllerDeviceList *remoteDevice =
           cc_instance->remoteDevices.FindByConnId(p_data->req_data.conn_id);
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
          ccsControlServiceInfo.call_state_desc) {
        LOG(INFO) << __func__ << " call_state_desc descriptor write";
        remoteDevice->call_state_notify = req_value;
        rsp->oper.WriteDescOp.value.push_back(CallStateInfo.index);
        rsp->oper.WriteDescOp.value.push_back(CallStateInfo.state);
        rsp->oper.WriteDescOp.value.push_back(CallStateInfo.flags);
        handle = ccsControlServiceInfo.call_state_handle;
      } else if(req.handle ==
        ccsControlServiceInfo.bearer_provider_name_desc) {
        remoteDevice->bearer_provider_name_notify = req_value;
        LOG(INFO) << __func__ << "bearer_provider_name_desc descriptor write";
        rsp->oper.WriteDescOp.value.assign(BearerProviderInfo.name,
            BearerProviderInfo.name + strlen((char*)BearerProviderInfo.name));
        handle = ccsControlServiceInfo.bearer_provider_name_handle;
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
      rsp->event = CCS_DESCRIPTOR_WRITE_RSP;
      rsp->remoteDevice = remoteDevice;
      break;
    }

    case BTA_GATTS_EXEC_WRITE_EVT: {
      p_data = (tBTA_GATTS*)param;
      //<TBD> need to check requirement
      break;
    }

    case BTA_GATTS_CLOSE_EVT: {
       //not required
       break;
    }

    case BTA_GATTS_PHY_UPDATE_EVT: {

      p_data = (tBTA_GATTS*)param;
      CallControllerDeviceList *remoteDevice =
        cc_instance->remoteDevices.FindByConnId(p_data->phy_update.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " device not found ignore phy update"
             << p_data->phy_update.status;
        status = BT_STATUS_FAIL;
        break;
      }
      rsp->event = CCS_PHY_UPDATE;
      rsp->oper.PhyOp.rx_phy = p_data->phy_update.rx_phy;
      rsp->oper.PhyOp.tx_phy = p_data->phy_update.tx_phy;
      rsp->remoteDevice = remoteDevice;
      break;
    }

    case BTA_GATTS_CONN_UPDATE_EVT: {
      p_data = (tBTA_GATTS*)param;
      CallControllerDeviceList *remoteDevice =
        cc_instance->remoteDevices.FindByConnId(p_data->phy_update.conn_id);
      if(remoteDevice == NULL) {
        LOG(INFO) << __func__ << " connection update device not found";
        break;
      }
      LOG(INFO) << __func__ << " connection update status" << p_data->phy_update.status;
      rsp->event = CCS_CONNECTION_UPDATE;
      rsp->oper.ConnectionUpdateOp.remoteDevice = remoteDevice;
      rsp->oper.ConnectionUpdateOp.remoteDevice->latency = p_data->conn_update.latency;
      rsp->oper.ConnectionUpdateOp.remoteDevice->timeout = p_data->conn_update.timeout;
      rsp->oper.ConnectionUpdateOp.remoteDevice->interval = p_data->conn_update.interval;
      rsp->oper.ConnectionUpdateOp.status = p_data->conn_update.status;
      rsp->remoteDevice = remoteDevice;
      break;
    }

    case CCS_ACTIVE_DEVICE_UPDATE:
    {
      tCCS_SET_ACTIVE_DEVICE *data = (tCCS_SET_ACTIVE_DEVICE *)param;
      LOG(INFO) << __func__ << " CCS_ACTIVE_DEVICE_UPDATE address " << data->address;
      if (cc_instance->remoteDevices.FindByAddress(data->address) != NULL) {
        cc_instance->remoteDevices.AddSetActiveDevice(data);
      }
      break;
    }
    case CCS_CONNECTION_CLOSE_EVENT:
    {
     break;
    }
    case CCS_CALL_STATE_UPDATE:
    {

   //   tCCS_CALL_STATE *data = (tCCS_CALL_STATE*) param;
    //  CallStateInfo.index = data->index;
    //  CallStateInfo.flags = data->flags;
    //  CallStateInfo.state = data->state;
      LOG(INFO) << __func__ << " CCS_CALL_STATE_UPDATE state: ";
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.call_state_handle;
      //rsp->oper.CallControllerOp.data.push_back(CallStateInfodata);
      memcpy(&rsp->oper.CallControllerOp.data, param, sizeof(CallStatelist));
      break;
    }
    case CCS_BEARER_NAME_UPDATE:
    {
      LOG(INFO) << __func__ << " CCS_BEARER_NAME_UPDATE";
      char *data = (char*) param;
      uint16_t len = strlen(data);
      memcpy(BearerProviderInfo.name, data, len);
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.bearer_provider_name_handle;
      rsp->oper.CallControllerOp.data.assign(BearerProviderInfo.name,
          BearerProviderInfo.name + len);

      break;
    }


    case CCS_BEARER_CURRENT_CALL_LIST_UPDATE:
    {
      LOG(INFO) << __func__ << " CCS_BEARER_CURRENT_CALL_LIST_UPDATE";
     // tCCS_BEARER_LIST_CURRENT_CALLS *data = (tCCS_BEARER_LIST_CURRENT_CALLS *) param;
      memcpy((void *)&BlccInfo, param, sizeof(tCCS_BEARER_LIST_CURRENT_CALLS));
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.bearer_list_currentcalls_handle;
   //   rsp->oper.CallControllerOp.data.push_back(param);
      memcpy(&rsp->oper.CallControllerOp.data, param, sizeof(tCCS_BEARER_LIST_CURRENT_CALLS));
      break;
    }

    case CCS_BEARER_SIGNAL_STRENGTH_UPDATE:
    {
      LOG(INFO) << __func__ << " CCS_BEARER_SIGNAL_STRENGTH_UPDATE";
      tCCS_BEARER_PROVIDER_INFO *data = (tCCS_BEARER_PROVIDER_INFO *) param;
      BearerProviderInfo.signal = data->signal;
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.bearer_signal_strength_handle;
     // rsp->oper.BearerProviderOp.signal.push_back(BearerProviderInfo.signal);
      rsp->oper.CallControllerOp.data.push_back(BearerProviderInfo.signal);
      break;
    }

    case CCS_BEARER_TECHNOLOGY_UPDATE:
    {
      LOG(INFO) << __func__ << " CCS_BEARER_TECHNOLOGY_UPDATE";
      tCCS_BEARER_PROVIDER_INFO *data = (tCCS_BEARER_PROVIDER_INFO *) param;
      BearerProviderInfo.technology_type = data->technology_type;
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.bearer_technology_handle;
      rsp->oper.CallControllerOp.data.push_back(BearerProviderInfo.technology_type);
      break;
    }

    case CCS_INCOMING_CALL_UPDATE:
    {
      LOG(INFO) << __func__ << "   CCS_INCOMING_CALL_UPDATE";
   //   tCCS_CALL_STATE* data = (tCCS_CALL_STATE *) param;
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.call_status_flags_handle;
      rsp->oper.CallControllerOp.data.push_back(BearerProviderInfo.technology_type);

      break;
    }
    case CCS_STATUS_FLAGS_UPDATE:
    {
      LOG(INFO) << __func__ << "   CCS_INCOMING_CALL_UPDATE";
   //   tCCS_STATUS_FLAGS *data = (tCCS_STATUS_FLAGS*) param;
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.call_status_flags_handle;
      rsp->oper.CallControllerOp.data.push_back(BearerProviderInfo.technology_type);
      break;
    }

    case CCS_CCID_UPDATE:
    {
      LOG(INFO) << __func__ << "   CCS_CCID_UPDATE";
      tCCS_CONTENT_CONTROL_ID *data = (tCCS_CONTENT_CONTROL_ID *) param;
      CcidInfo.ccid = (uint32_t)data->ccid;
      rsp->event = CCS_NOTIFY_ALL;
      rsp->handle = ccsControlServiceInfo.ccid_handle;
      rsp->oper.CallControllerOp.data.push_back(CcidInfo.ccid);
      break;
    }
    default:
      LOG(INFO) << __func__ << " event not matched !!";
      break;
  }

  if(rsp->event != CCS_NONE_EVENT) {
    LOG(INFO) << __func__ << " event to handler " << rsp->event;
    CCSHandler(rsp->event, rsp);
  }
  if(rsp) {
    LOG(INFO) << __func__ << "free rsp data";
    free(rsp);
  }
}



void BTCcCback(tBTA_GATTS_EVT event, tBTA_GATTS* param) {

   HandleCcsEvent((uint32_t)event, param);
}


 bool DeviceStateConnectionHandler(uint32_t event, void* param) {
  LOG(INFO) << __func__ << "  device connected handle " << event;
  tcc_resp_t *p_data = (tcc_resp_t *) param;
  switch (event) {

    case CCS_NOTIFY_ALL: {
      LOG(INFO) << __func__ << "  device notify all ";
      BTA_GATTS_HandleValueIndication(p_data->remoteDevice->conn_id, p_data->handle,
              p_data->oper.CallControllerOp.data, false);
      break;
    }

    case CCS_READ_RSP:

      LOG(INFO) << __func__ << "  device CCS_READ_RSP update " << event;
      BTA_GATTS_SendRsp(p_data->remoteDevice->conn_id, p_data->oper.ReadOp.trans_id,
          BT_STATUS_SUCCESS, &p_data->rsp_value);

      break;
    case CCS_DESCRIPTOR_READ_RSP:

      LOG(INFO) << __func__ << "  device CCS_DESCRIPTOR_READ_RSP update " << event;
      BTA_GATTS_SendRsp(p_data->remoteDevice->conn_id, p_data->oper.ReadDescOp.trans_id,
          BT_STATUS_SUCCESS, &p_data->rsp_value);

      break;
    case CCS_DESCRIPTOR_WRITE_RSP:
    {
      LOG(INFO) << __func__ << "  device CCS_DESCRIPTOR_WRITE_RSP update rsp :" << p_data->oper.WriteDescOp.need_rsp;
      tGATTS_RSP rsp_struct;
      rsp_struct.attr_value.handle = p_data->rsp_value.attr_value.handle;
      rsp_struct.attr_value.offset = p_data->rsp_value.attr_value.offset;
      if (p_data->remoteDevice->congested == false &&
            p_data->oper.WriteDescOp.need_rsp) {
      //send rsp to write
        LOG(INFO) << __func__ << " gett send rsp";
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
    case CCS_WRITE_RSP:
    {
      LOG(INFO) << __func__ << " device CCS_WRITE_RSP update " << event;
      bool need_rsp = p_data->oper.WriteOp.need_rsp;
      if (need_rsp) {
      BTA_GATTS_SendRsp(p_data->remoteDevice->conn_id, p_data->oper.WriteOp.char_handle,
          BT_STATUS_SUCCESS, &p_data->rsp_value);
      }
      break;
    }

    case CCS_CONNECTION_UPDATE:
    {
      LOG(INFO) << __func__ << " device cconnection update " << event;
      break;
    }
    case CCS_PHY_UPDATE:
    {
      LOG(INFO) << __func__ << " device CCS_PHY_UPDATE update " << event;
      p_data->remoteDevice->rx_phy = p_data->oper.PhyOp.rx_phy;
      p_data->remoteDevice->tx_phy = p_data->oper.PhyOp.tx_phy;
      break;
    }
    case CCS_MTU_UPDATE:
    {
      LOG(INFO) << __func__ << " device CCS_MTU_UPDATE update " << event;
      p_data->remoteDevice->mtu = p_data->oper.MtuOp.mtu;
      break;
    }
    case CCS_CONGESTION_UPDATE:
    {
      LOG(INFO) << __func__ << " device CCS_CONGESTION_UPDATE update " << event;
      p_data->remoteDevice->congested = p_data->oper.CongestionOp.congested;
     //<TBD> need to add queue if required
      break;
    }
    case CCS_DISCONNECTION:
    {
       //LOG(INFO) << __func__ << "  device CCS_DISCONNECTION remove " << event;
      cc_instance->remoteDevices.Remove(p_data->remoteDevice->peer_bda);
      cc_instance->ConnectionStateCallback(CCS_DISCONNECTED, p_data->remoteDevice->peer_bda);
      break;
    }
    case CCS_CONNECTION_CLOSE_EVENT: {
          LOG(INFO) << __func__ << "  device connection closing";
            // Close active connection
          if (p_data->remoteDevice->conn_id != 0)
            BTA_GATTS_Close(p_data->remoteDevice->conn_id);
          else
            BTA_GATTS_CancelOpen(ccsControlServiceInfo.server_if, p_data->remoteDevice->peer_bda, true);
            // Cancel pending background connections
            BTA_GATTS_CancelOpen(ccsControlServiceInfo.server_if, p_data->remoteDevice->peer_bda, false);
          break;
     }
     case CCS_BOND_STATE_CHANGE_EVENT:
          LOG(INFO) << __func__ << "Bond state change : ";
          cc_instance->remoteDevices.Remove(p_data->remoteDevice->peer_bda);
          break;
    default:
      LOG(INFO) << __func__ << "  event not matched";
      break;
  }

  return BT_STATUS_SUCCESS;
}


bool DeviceStateDisconnectedHandler(uint32_t event, void* param) {
  LOG(INFO) << __func__ << "  device disconnected handle " << event;
  tcc_resp_t *p_data = (tcc_resp_t *) param;
  switch (event) {
    case CCS_CONNECTION:
    {
      LOG(INFO) << __func__ << "  connection processing " << event;
      p_data->remoteDevice->state = CCS_CONNECTED;
      p_data->remoteDevice->call_state_notify = 0x00;
      p_data->remoteDevice->bearer_provider_name_notify = 0x00;
      p_data->remoteDevice->call_control_point_notify = 0x00;
      p_data->remoteDevice->bearer_technology_changed_notify = 0x00;
      p_data->remoteDevice->bearer_uci_notify = 0x00;
      p_data->remoteDevice->bearer_current_calls_list_notify = 0x00;
      p_data->remoteDevice->call_friendly_name_notify = 0x00;
      p_data->remoteDevice->call_termination_reason_notify = 0x00;
      p_data->remoteDevice->congested = false;
      // p_data->remoteDevice->conn_id;

      p_data->remoteDevice->timeout = 0;
      p_data->remoteDevice->latency = 0;
      p_data->remoteDevice->interval = 0;
      p_data->remoteDevice->rx_phy = 0;
      p_data->remoteDevice->tx_phy = 0;
      cc_instance->ConnectionStateCallback(CCS_CONNECTED, p_data->remoteDevice->peer_bda);
      break;
    }
    case CCS_MTU_UPDATE:
    case CCS_PHY_UPDATE:
    case CCS_DISCONNECTED:
    case CCS_READ_RSP:
    case CCS_DESCRIPTOR_READ_RSP:
    case CCS_WRITE_RSP:
    case CCS_DESCRIPTOR_WRITE_RSP:
    case CCS_NOTIFY_ALL:
    case CCS_CONGESTION_UPDATE:
    case CCS_DISCONNECTION:

    default:
      //ignore event
      LOG(INFO) << __func__ << "  Ignore event " << event;
      break;
  }
  return BT_STATUS_SUCCESS;
}


bool CCSHandler(uint32_t event, void* param) {

  tcc_resp_t *p_data = (tcc_resp_t *)param;

  CallControllerDeviceList *device = p_data->remoteDevice;
  LOG(INFO) << __func__ << " inactive ccs handle event "<< p_data->event;
  switch(p_data->event) {
    case CCS_NOTIFY_ALL: {

      std::vector<CallControllerDeviceList>notifyDevices = cc_instance->remoteDevices.FindNotifyDevices(p_data->handle);
      std::vector<CallControllerDeviceList>::iterator it;
      LOG(INFO) << __func__ << " Notify all handle "<< p_data->handle;
      if (notifyDevices.size() <= 0) {
         LOG(INFO) << __func__ << " No device register for notification";
         break;
      }
      for (it = notifyDevices.begin(); it != notifyDevices.end(); it++){
        LOG(INFO) << __func__ << " Notify all handle device id " << it->conn_id;
        p_data->remoteDevice = cc_instance->remoteDevices.FindByConnId(it->conn_id);
        it->DeviceStateHandlerPointer[it->state](p_data->event, p_data);
      }
      break;
    }
    case CCS_WRITE_RSP: {

      LOG(INFO) << __func__ << "CCS write response";

      //BTA_GATTS_SendRsp(p_data->req_data.conn_id, p_data->req_data.trans_id, BT_STATUS_SUCCESS, &rsp_struct);
      break;
    }
    case CCS_READ_RSP:
    case CCS_DESCRIPTOR_READ_RSP:
    case CCS_DESCRIPTOR_WRITE_RSP:
    case CCS_CONGESTION_UPDATE:
    case CCS_CONNECTION_UPDATE:
    case CCS_PHY_UPDATE:
    case CCS_CONNECTION:
      LOG(INFO) << __func__ << " calling device state" << device->state;
      device = p_data->remoteDevice;
      device->DeviceStateHandlerPointer[device->state](p_data->event, p_data);
      break;

      default:
      LOG(INFO) << __func__ << "  event is not in list";
      break;
    }

  return BT_STATUS_SUCCESS;

}

