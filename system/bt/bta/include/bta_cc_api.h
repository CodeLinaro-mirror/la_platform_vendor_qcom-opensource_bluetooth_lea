/*
 *Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 *Not a contribution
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
 * limitations under the License.
 */
#pragma once

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bta_gatt_api.h"
#include <hardware/bluetooth_callcontrol_callbacks.h>
#include <hardware/bluetooth_callcontrol_interface.h>

using bluetooth::Uuid;
using bluetooth::call_control::CallControllerCallbacks;
#define MAX_RESPONSE_DATA_LEN 255
#define MAX_CCS_CONNECTION   5

#define CALL_CONTROL_ACCEPT               0
#define CALL_CONTROL_TERMINATE            1
#define CALL_CONTROL_LOCALHOLD            2

typedef enum {
  CCS_NONE_EVENT = 120,
  CCS_INIT_EVENT,
  CCS_CLEANUP_EVENT,
  CCS_CALL_STATE_UPDATE,
  CCS_BEARER_NAME_UPDATE,
  CCS_BEARER_UCI_UPDATE,
  CCS_BEARER_URI_SCHEMES_SUPPORTED,
  CCS_UPDATE,
  CCS_OPT_OPCODES,
  CCS_BEARER_CURRENT_CALL_LIST_UPDATE,
  CCS_BEARER_SIGNAL_STRENGTH_UPDATE,
  CCS_SIGNAL_STRENGTH_REPORT_INTERVAL,
  CCS_STATUS_FLAGS_UPDATE,
  CCS_INCOMING_CALL_UPDATE,
  CCS_INCOMING_TARGET_URI_UPDATE,
  CCS_TERMINATION_REASON_UPDATE,
  CCS_BEARER_TECHNOLOGY_UPDATE,
  CCS_CCID_UPDATE,
  CCS_ACTIVE_DEVICE_UPDATE,
  CCS_CALL_CONTROL_RESPONSE,
  //events to handle in CCS state machine
  CCS_NOTIFY_ALL,
  CCS_WRITE_RSP,
  CCS_READ_RSP,
  CCS_DESCRIPTOR_WRITE_RSP,
  CCS_DESCRIPTOR_READ_RSP,
  CCS_CONNECTION,
  CCS_DISCONNECTION,
  CCS_CONNECTION_UPDATE,
  CCS_CONGESTION_UPDATE,
  CCS_PHY_UPDATE,
  CCS_MTU_UPDATE,
  CCS_SET_ACTIVE_DEVICE,
  CCS_CONNECTION_CLOSE_EVENT,
  CCS_BOND_STATE_CHANGE_EVENT,
}cc_event_t;

typedef enum {
  CCS_STATUS_SUCCESS = 1,
  CCS_OPCODE_NOT_SUPPORTED,
  CCS_OPCODE_UNSUCCESSFUL,
  CCS_INVALID_INDEX,
  CCS_STATE_MISMATCH,
  CCS_LACK_OF_RESOURCES,
  CCS_INVALID_OUTGOING_URI,
  CCS_CALL_STATE_INACTIVE,
}cc_error_t;

typedef enum {
  CCS_DISCONNECTED = 0x00,
  CCS_CONNECTED,
  CCS_MAX_DEVICE_STATE
} call_connect_state_t;

typedef enum {
  CCS_STATE_IDLE = 0x00,
  CCS_STATE_DIALING,
  CCS_STATE_RINGING,
  CCS_STATE_INCOMING,
  CCS_STATE_ACTIVE,
  CCS_STATE_LOCAL_HELD,
  CCS_STATE_TERMINATE,
} cc_state_t;
 //connection state machine
 bool DeviceStateConnectionHandler(uint32_t event, void* param);
 bool DeviceStateDisConnectingHandler(uint32_t event, void* param);
 bool DeviceStateDisconnectedHandler(uint32_t event, void* param);

typedef struct {
  int server_if;
  Uuid ccs_service_uuid;
  Uuid bearer_provider_name_uuid;
  Uuid call_control_point_uuid;
  Uuid call_control_point_opcode_supported_uuid;
  Uuid bearer_uci_uuid;
  Uuid bearer_technology_uuid;
  Uuid bearer_uri_schemes_supported_uuid;
  Uuid bearer_signal_strength_uuid;
  Uuid bearer_signal_strength_report_interval_uuid;
  Uuid bearer_list_currentcalls_uuid;
  Uuid incoming_call_target_beareruri_uuid;
  Uuid call_status_flags_uuid;
  Uuid call_state_uuid;
  Uuid gtbs_ccid_uuid;
  Uuid call_termination_reason_uuid;
  Uuid incoming_call_uuid;
  Uuid call_friendly_name_uuid;
  //handle for characteristics
  uint16_t call_state_handle;
  uint16_t bearer_provider_name_handle;
  uint16_t call_control_point_opcode_supported_handle;
  uint16_t call_control_point_handle;
  uint16_t bearer_uci_handle;
  uint16_t bearer_technology_handle;
  uint16_t bearer_uri_schemes_supported_handle;
  uint16_t bearer_signal_strength_handle;
  uint16_t bearer_signal_strength_report_interval_handle;
  uint16_t bearer_list_currentcalls_handle;
  uint16_t incoming_call_target_beareruri_handle;
  uint16_t call_status_flags_handle;
  uint16_t call_termination_reason_handle;
  uint16_t incoming_call_handle;
  uint16_t call_friendly_name_handle;
  uint16_t ccid_handle;
  uint16_t call_state_desc;
  uint16_t bearer_provider_name_desc;
  uint16_t call_control_point_opcode_supported_desc;
  uint16_t call_control_point_desc;
  uint16_t bearer_uci_desc;
  uint16_t bearer_technology_desc;
  uint16_t bearer_uri_schemes_supported_desc;
  uint16_t bearer_signal_strength_desc;
  uint16_t bearer_signal_strength_report_interval_desc;
  uint16_t bearer_list_currentcalls_desc;
  uint16_t incoming_call_target_bearerURI_desc;
  uint16_t call_status_flags_desc;
  uint16_t call_termination_reason_desc;
  uint16_t incoming_call_desc;
  uint16_t call_friendly_name_desc;
  uint16_t ccid_desc;
}CcsControlServiceInfo_t;

typedef struct {
  call_connect_state_t state;
  uint16_t call_state_notify;
  uint16_t bearer_provider_name_notify;
  uint16_t call_control_point_notify;
  uint16_t call_control_point_opcode_supported_notify;
  uint16_t bearer_technology_changed_notify;
  uint16_t bearer_uci_notify;
  uint16_t bearer_uri_schemes_supported_notify;
  uint16_t bearer_current_calls_list_notify;
  uint16_t bearer_signal_strength_notify;
  uint16_t bearer_signal_strength_report_interval_notify;
  uint16_t incoming_call_state_notify;
  uint16_t incoming_call_target_URI_notify;
  uint16_t status_flags_notify;
  uint16_t call_termination_reason_notify;
  uint16_t call_friendly_name_notify;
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
  bool (*DeviceStateHandlerPointer[2])(uint32_t event, void* param);
}CallControllerDeviceList;

typedef struct {
  std::vector<RawAddress> address;
  int set_id;
}CallActiveDevice;

typedef struct {
  uint8_t status;
  uint16_t notification;
  uint32_t trans_id;
  uint32_t desc_handle;
  uint32_t char_handle;
  bool need_rsp;
  bool prep_rsp;
  //is to send notification
  std::vector<uint8_t> value; //[MAX_RESPONSE_DATA_LEN];
}tCCS_CHAR_DESC_WRITE;

typedef struct {
  uint8_t status;
  uint32_t trans_id;
  uint32_t desc_handle;
  uint32_t char_handle;
}tCCS_CHAR_DESC_READ;

typedef struct {
  uint8_t status;
  uint32_t trans_id;
  uint32_t char_handle;
}tCCS_CHAR_GATT_READ;

typedef struct {
  uint8_t status;
  bool need_rsp;
  bool prep_rsp;
  uint16_t offset;
  uint16_t trans_id;
  uint32_t char_handle;
  //is to send notification
  int data;
}tCCS_CHAR_WRITE;

typedef struct {
  uint8_t status;
  CallControllerDeviceList remoteDevice;
}tCCS_CONNECTION;

typedef struct {
  uint8_t status;
  CallControllerDeviceList *remoteDevice;
}tCCS_CONN_UPDATE;

typedef struct {
  uint8_t status;
  CallControllerDeviceList *remoteDevice;
}tCCS_DISCONNECTION;

typedef struct {
  bool congested;
  CallControllerDeviceList *remoteDevice;
} tCCS_CONGESTION;

typedef struct {
  uint8_t status;
  uint8_t tx_phy;
  uint8_t rx_phy;
  CallControllerDeviceList *remoteDevice;
} tCCS_PHY;

typedef struct {
  uint8_t status;
  uint16_t mtu;
  CallControllerDeviceList *remoteDevice;
} tCCS_MTU;

typedef struct {
  uint8_t index;
  uint8_t state;
  uint8_t flags;
}tCCS_CALL_STATE;

typedef struct {
 uint8_t index;
 char* incoming_target_uri;
}tCCS_INCOMING_CALL_URI;

typedef struct {
  uint32_t operation;
  uint8_t  index;
  uint8_t supported_flags;
  uint32_t ccid;
}tCCS_CALL_CONTROL_POINT;

typedef struct {
 uint8_t opcode;
 uint8_t index;
 uint8_t  response_status;
}tCCS_CALL_CONTROL_RESPONSE;

typedef struct {
  uint8_t supported_flags;
}tCCS_STATUS_FLAGS;

typedef struct {
  uint32_t ccid;
}tCCS_CONTENT_CONTROL_ID;

typedef struct {
  RawAddress addr;
}tCCS_CONNECTION_CLOSE;


typedef struct {
  uint8_t list_length;
  uint8_t call_index;
  uint8_t call_state;
  uint8_t call_flags;
  char* call_uri;
 }tCCS_BEARER_LIST_CURRENT_CALLS;

typedef struct {
  uint8_t *name;
  uint8_t  *uci;
  uint8_t  technology_type;
  uint8_t signal;
  uint8_t signal_report_interval;
  uint8_t* bearer_schemes_list;
}tCCS_BEARER_PROVIDER_INFO;

typedef struct {
  bool status;
}tCCS_BEARER_URI_SCHEMES;


typedef struct {
  RawAddress address;
  uint16_t set_id;
}tCCS_SET_ACTIVE_DEVICE;

typedef struct {
  std::vector<uint8_t> data;
}tCALL_CONTROL_UPDATE;

union CALL_CONTROL_OPERATION{
  tCALL_CONTROL_UPDATE CallControllerOp;
  tCCS_BEARER_PROVIDER_INFO BearerProviderOp;
  tCCS_BEARER_LIST_CURRENT_CALLS BlccInfoOp;
  tCCS_CONTENT_CONTROL_ID  CcContentControlIdOp;
  tCCS_SET_ACTIVE_DEVICE SetActiveDeviceOp;
  tCCS_CHAR_DESC_WRITE WriteDescOp;
  tCCS_CHAR_DESC_READ ReadDescOp;
  tCCS_CHAR_WRITE WriteOp;
  tCCS_CHAR_GATT_READ ReadOp;
  tCCS_CONNECTION ConnectionOp;
  tCCS_CONN_UPDATE ConnectionUpdateOp;
  tCCS_DISCONNECTION DisconnectionOp;
  tCCS_CONGESTION CongestionOp;
  tCCS_MTU MtuOp;
  tCCS_PHY PhyOp;
};

typedef union CALL_CONTROL_OPERATION tCCS_OPERATION;

typedef struct {
  uint32_t event;
  uint16_t handle;
  uint16_t status;
  CallControllerDeviceList *remoteDevice;
  tGATTS_RSP rsp_value;
  tCCS_OPERATION oper;
 }tcc_resp_t;

class CallController {

  public:
  virtual ~CallController() = default;
  static void Initialize(bluetooth::call_control::CallControllerCallbacks* callbacks,
                     Uuid app_id, int max_ccs_clients, bool inband_ringing_enabled);
  static void CleanUp();
  static CallController* Get();
  static bool isCcServiceRunnig();

  virtual void CallState(int index, int state, int flags) = 0;
  virtual void BearerInfoName(uint8_t* bearer_name) = 0;
  virtual void updateBearerTechnology(int tech_type) = 0;
  virtual void updateSupportedBearerList(uint8_t* list) = 0;
  virtual void IncomingCallTargetUri(int index, char* uri) = 0;
  virtual void updateBearerSignalStrength(int signal) = 0;
  virtual void updateStatusFlags(uint8_t status_flag) = 0;
// virtual void UpdateCurrentCallList(int num_of_calls, int[]indices, int[] callStates, int[]flags, uint8_t outgoing_uri[],
  //                                    int calltype[]) = 0;

  virtual void CallControlOptionalOpSUpported(int feature) = 0;
  virtual void callControlResponse(uint8_t op, uint8_t index, uint32_t status)= 0;
  virtual void SetActiveDevice(const RawAddress& address, int setId) = 0;
  virtual void ContentControlId(uint32_t ccid) = 0;
  virtual void Disconnect(const RawAddress& bd_add) = 0;
};

void HandleCcsEvent(uint32_t event, void* param);
bool CCSHandler(uint32_t event, void* param);
