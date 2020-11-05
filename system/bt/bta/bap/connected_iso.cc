/******************************************************************************
 *  Copyright (c) 2020, The Linux Foundation. All rights reserved.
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

#include "bta_bap_uclient_api.h"
#include "btm_int.h"
#include <list>
#include "state_machine.h"
#include "stack/include/btm_ble_api_types.h"
#include "bt_trace.h"

namespace bluetooth {
namespace bap {
namespace cis {

typedef struct {
  uint8_t status;
  uint16_t cis_handle;
  uint8_t reason;
} tBTM_BLE_CIS_DISCONNECTED_EVT_PARAM;

typedef struct {
  uint8_t status;
  uint16_t conn_handle;
} tBTM_BLE_CIS_DATA_PATH_EVT_PARAM;

typedef struct {
uint8_t status;
uint8_t cig_id;
} tBTM_BLE_SET_CIG_REMOVE_PARAM;

struct CIS;
class CisInterfaceCallbacks;
using bluetooth::bap::cis::CisInterfaceCallbacks;

struct tIsoSetUpDataPath {
  uint16_t conn_handle;
  uint8_t data_path_direction;
  uint8_t data_path_id;
};

struct tIsoRemoveDataPath {
  uint16_t conn_handle;
  uint8_t data_path_direction;
};

enum IsoHciEvent {
  CIG_CONFIGURE_REQ = 0,
  CIG_CONFIGURED_EVT,
  CIS_CREATE_REQ,
  CIS_STATUS_EVT,
  CIS_ESTABLISHED_EVT,
  CIS_DISCONNECT_REQ,
  CIS_DISCONNECTED_EVT,
  CIG_REMOVE_REQ,
  CIG_REMOVED_EVT,
  SETUP_DATA_PATH_REQ,
  SETUP_DATA_PATH_DONE_EVT,
  REMOVE_DATA_PATH_REQ,
  REMOVE_DATA_PATH_DONE_EVT
};

struct DataPathNode {
  IsoHciEvent type;
  union {
    tIsoSetUpDataPath setup_datapath;
    tIsoRemoveDataPath rmv_datapath;
  };
};

class CisStateMachine : public bluetooth::common::StateMachine {
 public:
  enum {
    kStateReady,   //
    kStateDestroying,
    kStateEstablishing,  //
    kStateEstablished,  //
    kStateStarting,  //
    kStateStreaming,  //
    kStateStopping,  //
    kStateBiDirStreaming,  //
  };

  class StateReady : public State {
   public:
    StateReady(CisStateMachine& sm)
        : State(sm, kStateReady), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  class StateDestroying : public State {
   public:
    StateDestroying(CisStateMachine& sm)
        : State(sm, kStateDestroying), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  class StateEstablishing : public State {
   public:
    StateEstablishing(CisStateMachine& sm)
        : State(sm, kStateEstablishing), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  class StateEstablished : public State {
   public:
    StateEstablished(CisStateMachine& sm)
        : State(sm, kStateEstablished), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  class StateStarting : public State {
   public:
    StateStarting(CisStateMachine& sm)
        : State(sm, kStateStarting), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  class StateStreaming : public State {
   public:
    StateStreaming(CisStateMachine& sm)
        : State(sm, kStateStreaming), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  class StateStopping : public State {
   public:
    StateStopping(CisStateMachine& sm)
        : State(sm, kStateStopping), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  class StateBiDirStreaming : public State {
   public:
    StateBiDirStreaming(CisStateMachine& sm)
        : State(sm, kStateBiDirStreaming), cis_(sm.GetCis()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    CIS &cis_;
  };

  CisStateMachine(CIS &cis) :
       cis(cis) {
    state_ready_ = new StateReady(*this);
    state_destroying_ = new StateDestroying(*this);
    state_establishing_ = new StateEstablishing(*this);
    state_established_ = new StateEstablished(*this);
    state_starting_ = new StateStarting(*this);
    state_streaming_ = new StateStreaming(*this);
    state_stopping_ = new StateStopping(*this);
    state_bidir_streaming_ = new StateBiDirStreaming(*this);

    AddState(state_ready_);
    AddState(state_destroying_);
    AddState(state_establishing_);
    AddState(state_established_);
    AddState(state_starting_);
    AddState(state_streaming_);
    AddState(state_stopping_);
    AddState(state_bidir_streaming_);

    SetInitialState(state_ready_);
  }

  CIS  &GetCis() { return cis; }

 private:
  CIS &cis;
  StateReady *state_ready_;
  StateDestroying *state_destroying_;
  StateEstablishing *state_establishing_;
  StateEstablished *state_established_;
  StateStarting *state_starting_;
  StateStreaming *state_streaming_;
  StateStopping *state_stopping_;
  StateBiDirStreaming *state_bidir_streaming_;
};

struct CIS {
  uint8_t cig_id;
  uint8_t cis_id;
  uint16_t cis_handle;
  bool to_air_streaming;
  bool from_air_streaming;
  uint8_t datapath_status;
  uint8_t disc_direction;
  uint8_t direction; // input or output or both
  CisInterfaceCallbacks *cis_callback;
  RawAddress peer_bda;
  //CISConfig &cis_config;
  CISConfig *cis_config;
  CisStateMachine cis_sm;
  CisState cis_state;
  std::list <DataPathNode> datapath_queue;

  CIS(uint8_t cig_id, uint8_t cis_id, uint8_t direction,
      CisInterfaceCallbacks* callback):
      cig_id(cig_id), cis_id(cis_id), direction(direction),
      cis_callback(callback),
      cis_sm(*this) {
      to_air_streaming = false;
      from_air_streaming = false;
    }
};

struct CreateCisNode {
  uint8_t cig_id;
  uint8_t cis_id;
  RawAddress peer_bda;
};

struct CIG {
  CIGConfig cig_config;
  CigState cig_state;
  std::map<RawAddress, uint8_t> clients_list; // address and count
  std::map<uint8_t, CIS *> cis_list; // cis id to CIS
};

class CisInterfaceImpl;
CisInterfaceImpl *instance;

static void hci_cig_param_callback(tBTM_BLE_SET_CIG_RET_PARAM *param);
static void hci_cig_remove_param_callback(uint8_t status, uint8_t cig_id);
static void hci_cis_create_status_callback ( uint8_t status);
static void hci_cis_create_callback (tBTM_BLE_CIS_ESTABLISHED_EVT_PARAM * param);
static void hci_cis_setup_datapath_callback ( uint8_t status, uint16_t conn_handle);
static void hci_cis_disconnect_callback (uint8_t status, uint16_t cis_handle,
                                         uint8_t reason);
static void hci_cis_remove_datapath_callback (uint8_t status,
                                              uint16_t conn_handle);

void CisStateMachine::StateReady::OnEnter() {
  LOG(INFO) << "CIS State: Ready";
  cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                     cis_.direction,
                     CisState::READY);
}

void CisStateMachine::StateReady::OnExit() {

}

bool CisStateMachine::StateReady::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  bool cis_status = true;
  switch (event) {
    case CIS_CREATE_REQ: {
      tBTM_BLE_ISO_CREATE_CIS_CMD_PARAM cmd_data;
      RawAddress *bda = (RawAddress *) p_data;
      cmd_data.cis_count = 1;
      cmd_data.p_cb = &hci_cis_create_status_callback;
      cmd_data.p_evt_cb = &hci_cis_create_callback;
      tACL_CONN* acl = btm_bda_to_acl(*bda, BT_TRANSPORT_LE);
      if(!acl) {
        BTIF_TRACE_DEBUG("%s create_cis return ", __func__);
        return false;
      }
      tBTM_BLE_CHANNEL_MAP map = { .cis_conn_handle = cis_.cis_handle,
                                   .acl_conn_handle = acl->hci_handle };
      cmd_data.link_conn_handles.push_back(map);
      if(BTM_BleCreateCis(&cmd_data) == HCI_SUCCESS)
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateEstablishing);
    } break;
    default:
      cis_status = false;
      break;
  }
  return cis_status;
}


void CisStateMachine::StateDestroying::OnEnter() {
  LOG(INFO) << "CIS State: StateDestroying";
}

void CisStateMachine::StateDestroying::OnExit() {

}

bool CisStateMachine::StateDestroying::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  bool cis_status = true;
  switch (event) {
    case CIS_DISCONNECTED_EVT: {
      tBTM_BLE_CIS_DISCONNECTED_EVT_PARAM *param =
                    (tBTM_BLE_CIS_DISCONNECTED_EVT_PARAM *) p_data;
      if(param->status != ISO_HCI_SUCCESS) {
        LOG(ERROR) <<__func__  << " cis disconnection failed";
        cis_.cis_sm.TransitionTo(cis_.cis_sm.PreviousStateId());
      } else {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateReady);
      }
    } break;
    default:
      cis_status = false;
      break;
  }
  return cis_status;
}


void CisStateMachine::StateEstablishing::OnEnter() {
  LOG(INFO) << "CIS State: StateEstablishing";
}

void CisStateMachine::StateEstablishing::OnExit() {

}

bool CisStateMachine::StateEstablishing::ProcessEvent(uint32_t event,
                                                      void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  bool cis_status = true;
  switch (event) {
    case CIS_STATUS_EVT: {
      uint8_t status = *((uint8_t *)(p_data));
      if(status != ISO_HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateReady);
      }
    } break;
    case CIS_ESTABLISHED_EVT: {
      tBTM_BLE_CIS_ESTABLISHED_EVT_PARAM *param =
                     (tBTM_BLE_CIS_ESTABLISHED_EVT_PARAM *) p_data;
      if(param->status != ISO_HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateReady);
      } else {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateEstablished);

      }
    } break;
    default:
      cis_status = false;
      break;
  }
  return cis_status;
}

void CisStateMachine::StateEstablished::OnEnter() {
  LOG(INFO) << "CIS State: Established";
  // pop out the first entry as it is processed now.
  if(!cis_.datapath_queue.empty()) {
    if(cis_.datapath_status == ISO_HCI_SUCCESS) {
      DataPathNode node = cis_.datapath_queue.front();
      if(node.type == REMOVE_DATA_PATH_REQ) {
        uint8_t direction = node.rmv_datapath.data_path_direction;
        if( direction == DIR_TO_AIR) {
          cis_.to_air_streaming = false;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                  DIR_TO_AIR,
                                  CisState::ESTABLISHED);
        } else if( direction == DIR_FROM_AIR) {
          cis_.from_air_streaming = false;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                  DIR_FROM_AIR,
                                  CisState::ESTABLISHED);
        }
      }
    }
    cis_.datapath_queue.pop_front();
  } else {
    // state transition from Establishing to Established
    cis_.disc_direction = cis_.direction;
    cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                       cis_.direction,
                       CisState::ESTABLISHED);
  }

  // expect the queue entry to be of setup datapath only
  if(!cis_.datapath_queue.empty()) {
    DataPathNode node = cis_.datapath_queue.front();
    if(node.type == SETUP_DATA_PATH_REQ) {
      tBTM_BLE_SET_ISO_DATA_PATH_PARAM p_params;
      p_params.conn_handle = node.setup_datapath.conn_handle;
      p_params.data_path_dir = node.setup_datapath.data_path_direction >> 1;
      p_params.data_path_id = node.setup_datapath.data_path_id;
      p_params.codec_id[0] = 0x06;
      memset(&p_params.codec_id[1], 0x00, sizeof(p_params.codec_id) - 1);
      memset(&p_params.cont_delay, 0x00, sizeof(p_params.cont_delay));
      p_params.codec_config_length = 0x00;
      p_params.codec_config = nullptr;
      p_params.p_cb = &hci_cis_setup_datapath_callback;
      if(BTM_BleSetIsoDataPath(&p_params) != HCI_SUCCESS) {
        LOG(ERROR) << "Setup Datapath Failed";
        cis_.datapath_queue.pop_front();
      } else {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStarting);
      }
    } else {
      LOG(ERROR) << "Unexpected entry";
    }
  }
}

void CisStateMachine::StateEstablished::OnExit() {

}

bool CisStateMachine::StateEstablished::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  switch (event) {
    case SETUP_DATA_PATH_REQ: {
      tIsoSetUpDataPath *data_path_info = (tIsoSetUpDataPath *) p_data;
      tBTM_BLE_SET_ISO_DATA_PATH_PARAM p_params;
      p_params.conn_handle = cis_.cis_handle;
      p_params.data_path_dir = data_path_info->data_path_direction >> 1;
      p_params.data_path_id = data_path_info->data_path_id;
      p_params.codec_id[0] = 0x06;
      memset(&p_params.codec_id[1], 0x00, sizeof(p_params.codec_id) - 1);
      memset(&p_params.cont_delay, 0x00, sizeof(p_params.cont_delay));
      p_params.codec_config_length = 0x00;
      p_params.codec_config = nullptr;
      p_params.p_cb = &hci_cis_setup_datapath_callback;
      if(BTM_BleSetIsoDataPath(&p_params) == HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStarting);
        DataPathNode node = {
                             .type = SETUP_DATA_PATH_REQ,
                             .setup_datapath = {
                              .conn_handle =  cis_.cis_handle,
                              .data_path_direction  =
                                  data_path_info->data_path_direction,
                              .data_path_id = data_path_info->data_path_id
                             },
                            };
        cis_.datapath_queue.push_back(node);
      }
    } break;
    case CIS_DISCONNECT_REQ:
      if(BTM_BleIsoCisDisconnect(cis_.cis_handle, 0x13 ,
                                 &hci_cis_disconnect_callback) ==
                                 HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateDestroying);
      }
      break;
    default:
      break;
  }
  return true;
}

void CisStateMachine::StateStarting::OnEnter() {
  LOG(INFO) << "CIS State: Starting";
}

void CisStateMachine::StateStarting::OnExit() {

}

bool CisStateMachine::StateStarting::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  bool cis_status = true;
  switch (event) {
    case SETUP_DATA_PATH_DONE_EVT: {
      tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *param =
                  (tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *) p_data;
      cis_.datapath_status = param->status;
      if(cis_.cis_sm.PreviousStateId() == CisStateMachine::kStateEstablished) {
        if(param->status != ISO_HCI_SUCCESS) {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateEstablished);
        } else {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateStreaming);
        }
      } else if(cis_.cis_sm.PreviousStateId() ==
                             CisStateMachine::kStateStreaming) {
        if(param->status != ISO_HCI_SUCCESS) {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateStreaming);
        } else {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateBiDirStreaming);
        }
      }
    } break;
    case SETUP_DATA_PATH_REQ: {  // add them to the queue
      // TODO to add proper checks to reject the request
      tIsoSetUpDataPath *data_path_info = (tIsoSetUpDataPath *) p_data;

      DataPathNode node = {
                           .type = SETUP_DATA_PATH_REQ,
                           .setup_datapath = {
                           .conn_handle =  cis_.cis_handle,
                           .data_path_direction  =
                                data_path_info->data_path_direction,
                            .data_path_id = data_path_info->data_path_id
                           }
                          };

      cis_.datapath_queue.push_back(node);
    } break;
    case REMOVE_DATA_PATH_REQ: {
      // TODO to add proper checks to reject the request
      uint8_t  *direction = (uint8_t *) p_data;

      DataPathNode node = {
                           .type = REMOVE_DATA_PATH_REQ,
                           .rmv_datapath = {
                           .conn_handle =  cis_.cis_handle,
                           .data_path_direction  = *direction
                           }
                          };
      cis_.datapath_queue.push_back(node);
    } break;
    case CIS_DISCONNECT_REQ:
      if(BTM_BleIsoCisDisconnect(cis_.cis_handle, 0x13 ,
                                 &hci_cis_disconnect_callback) ==
                                 HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateDestroying);
      }
      break;
    default:
      cis_status = false;
      break;
  }
  return cis_status;
}

void CisStateMachine::StateStopping::OnEnter() {
  LOG(INFO) << "CIS State: StateStopping";
}

void CisStateMachine::StateStopping::OnExit() {

}

bool CisStateMachine::StateStopping::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  bool cis_status = true;
  switch (event) {
    case REMOVE_DATA_PATH_DONE_EVT: {
      tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *param =
              (tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *) p_data;
      cis_.datapath_status = param->status;
      if(cis_.cis_sm.PreviousStateId() == CisStateMachine::kStateStreaming) {
        if(param->status != ISO_HCI_SUCCESS) {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateStreaming);
        } else {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateEstablished);
        }
      } else if(cis_.cis_sm.PreviousStateId() ==
                  CisStateMachine::kStateBiDirStreaming) {
        if(param->status != ISO_HCI_SUCCESS) {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateBiDirStreaming);
        } else {
          cis_.cis_sm.TransitionTo(CisStateMachine::kStateStreaming);
        }
      }
    } break;
    case SETUP_DATA_PATH_REQ: {  // add them to the queue
      // TODO to add proper checks to reject the request
      tIsoSetUpDataPath *data_path_info = (tIsoSetUpDataPath *) p_data;

      DataPathNode node = {
                           .type = SETUP_DATA_PATH_REQ,
                           .setup_datapath = {
                           .conn_handle =  cis_.cis_handle,
                           .data_path_direction  =
                                data_path_info->data_path_direction,
                            .data_path_id = data_path_info->data_path_id
                           }
                          };

      cis_.datapath_queue.push_back(node);
    } break;
    case REMOVE_DATA_PATH_REQ: {
      // TODO to add proper checks to reject the request
      uint8_t  *direction = (uint8_t *) p_data;

      DataPathNode node = {
                           .type = REMOVE_DATA_PATH_REQ,
                           .rmv_datapath = {
                           .conn_handle =  cis_.cis_handle,
                           .data_path_direction  = *direction
                           }
                          };
      cis_.datapath_queue.push_back(node);
    } break;
    case CIS_DISCONNECT_REQ:
      if(BTM_BleIsoCisDisconnect(cis_.cis_handle, 0x13 ,
                                 &hci_cis_disconnect_callback) ==
                                 HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateDestroying);
      }
      break;
    default:
      cis_status = false;
      break;
  }
  return cis_status;
}

void CisStateMachine::StateStreaming::OnEnter() {
  LOG(INFO) << "CIS State: Streaming";
  // pop out the first entry as it is processed now.
  if(!cis_.datapath_queue.empty()) {
    if(cis_.datapath_status == ISO_HCI_SUCCESS) {
      DataPathNode node = cis_.datapath_queue.front();
      if(node.type == REMOVE_DATA_PATH_REQ) {
        uint8_t direction = node.rmv_datapath.data_path_direction;
        if( direction == DIR_TO_AIR) {
          cis_.to_air_streaming = false;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                DIR_TO_AIR,
                                CisState::ESTABLISHED);
        } else if( direction == DIR_TO_AIR) {
          cis_.from_air_streaming = false;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                DIR_FROM_AIR,
                                CisState::ESTABLISHED);
        }
      } else if(node.type == SETUP_DATA_PATH_REQ) {
        uint8_t direction = node.setup_datapath.data_path_direction;
        if(direction == DIR_TO_AIR) {
          cis_.to_air_streaming = true;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                DIR_TO_AIR,
                                CisState::STREAMING);
        } else if( direction == DIR_FROM_AIR) {
          cis_.from_air_streaming = true;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                DIR_FROM_AIR,
                                CisState::STREAMING);
        }
      }
    }
    cis_.datapath_queue.pop_front();
  }
  // expect the queue entry to be of setup or remove datapath only
  if(!cis_.datapath_queue.empty()) {
    DataPathNode node = cis_.datapath_queue.front();
    if(node.type == SETUP_DATA_PATH_REQ) {
      tBTM_BLE_SET_ISO_DATA_PATH_PARAM p_params;
      p_params.conn_handle = node.setup_datapath.conn_handle;
      p_params.data_path_dir = node.setup_datapath.data_path_direction >> 1;
      p_params.data_path_id = node.setup_datapath.data_path_id;
      p_params.codec_id[0] = 0x06;
      memset(&p_params.codec_id[1], 0x00, sizeof(p_params.codec_id) - 1);
      memset(&p_params.cont_delay, 0x00, sizeof(p_params.cont_delay));
      p_params.codec_config_length = 0x00;
      p_params.codec_config = nullptr;
      p_params.p_cb = &hci_cis_setup_datapath_callback;
      if(BTM_BleSetIsoDataPath(&p_params) != HCI_SUCCESS) {
        LOG(ERROR) << "Setup Datapath Failed";
        cis_.datapath_queue.pop_front();
      } else {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStarting);
      }
    } else if(node.type == REMOVE_DATA_PATH_REQ) {
      if(BTM_BleRemoveIsoDataPath(node.rmv_datapath.conn_handle,
                  node.rmv_datapath.data_path_direction,
                  &hci_cis_remove_datapath_callback) != HCI_SUCCESS) {
        LOG(ERROR) << "Remove Datapath Failed";
        cis_.datapath_queue.pop_front();
      } else {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStopping);
      }
    } else {
      LOG(ERROR) << "Unexpected entry";
    }
  }
}

void CisStateMachine::StateStreaming::OnExit() {

}

bool CisStateMachine::StateStreaming::ProcessEvent(uint32_t event,
                                                   void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  switch (event) {
    case SETUP_DATA_PATH_REQ: {
      tIsoSetUpDataPath *data_path_info = (tIsoSetUpDataPath *) p_data;
      tBTM_BLE_SET_ISO_DATA_PATH_PARAM p_params;
      p_params.conn_handle = cis_.cis_handle;
      p_params.data_path_dir = data_path_info->data_path_direction >> 1;
      p_params.data_path_id = data_path_info->data_path_id;
      p_params.codec_id[0] = 0x06;
      memset(&p_params.codec_id[1], 0x00, sizeof(p_params.codec_id) - 1);
      memset(&p_params.cont_delay, 0x00, sizeof(p_params.cont_delay));
      p_params.codec_config_length = 0x00;
      p_params.codec_config = nullptr;
      p_params.p_cb = &hci_cis_setup_datapath_callback;
      if(BTM_BleSetIsoDataPath(&p_params) == HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStarting);
        DataPathNode node = {
                             .type = SETUP_DATA_PATH_REQ,
                             .setup_datapath = {
                             .conn_handle =  cis_.cis_handle,
                             .data_path_direction  =
                                  data_path_info->data_path_direction,
                              .data_path_id = data_path_info->data_path_id
                             }
                            };
        cis_.datapath_queue.push_back(node);
      }
    } break;
    case REMOVE_DATA_PATH_REQ: {
      uint8_t direction = *((uint8_t *) p_data);
      if(BTM_BleRemoveIsoDataPath(cis_.cis_handle, direction,
                  &hci_cis_remove_datapath_callback) == HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStopping);
        DataPathNode node = {
                             .type = REMOVE_DATA_PATH_REQ,
                             .rmv_datapath = {
                             .conn_handle =  cis_.cis_handle,
                             .data_path_direction = direction
                             }
                            };
        cis_.datapath_queue.push_back(node);
      }
    } break;
    case CIS_DISCONNECT_REQ:
      if(BTM_BleIsoCisDisconnect(cis_.cis_handle, 0x13 ,
                                 &hci_cis_disconnect_callback) ==
                                 HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateDestroying);
      }
      break;
    default:
      break;
  }
  return true;
}

void CisStateMachine::StateBiDirStreaming::OnEnter() {
  LOG(INFO) << "CIS State: BiDirStreaming";
  // pop out the first entry as it is processed now.
  if(!cis_.datapath_queue.empty()) {
    if(cis_.datapath_status == ISO_HCI_SUCCESS) {
      DataPathNode node = cis_.datapath_queue.front();
      if(node.type == SETUP_DATA_PATH_REQ) {
        uint8_t direction = node.setup_datapath.data_path_direction;
        if(direction == DIR_TO_AIR) {
          cis_.to_air_streaming = true;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                  DIR_TO_AIR,
                                  CisState::STREAMING);
        } else if( direction == DIR_FROM_AIR) {
          cis_.from_air_streaming = true;
          cis_.cis_callback->OnCisState(cis_.cig_id, cis_.cis_id,
                                  DIR_FROM_AIR,
                                  CisState::STREAMING);
        }
      }
    }
    cis_.datapath_queue.pop_front();
  }
  // expect the queue entry to be of remove datapath only
  if(!cis_.datapath_queue.empty()) {
    DataPathNode node = cis_.datapath_queue.front();
    if(node.type == REMOVE_DATA_PATH_REQ) {
      if(BTM_BleRemoveIsoDataPath(node.rmv_datapath.conn_handle,
                  node.rmv_datapath.data_path_direction,
                  &hci_cis_remove_datapath_callback) != HCI_SUCCESS) {
        LOG(ERROR) << "Remove Datapath Failed";
        cis_.datapath_queue.pop_front();
      } else {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStopping);
      }
    } else {
      LOG(ERROR) << "Unexpected entry";
    }
  }
}

void CisStateMachine::StateBiDirStreaming::OnExit() {

}

bool CisStateMachine::StateBiDirStreaming::ProcessEvent(uint32_t event,
                                                        void* p_data) {
  LOG(ERROR) <<__func__  <<" state " <<cis_.cis_sm.StateId() <<" " <<loghex(event);
  LOG(ERROR) <<__func__  << " cis id" << loghex(cis_.cis_id);
  LOG(ERROR) <<__func__  << " cis handle" << loghex(cis_.cis_handle);
  switch (event) {
    case REMOVE_DATA_PATH_REQ: {
      uint8_t direction = *((uint8_t *) p_data);
      if(BTM_BleRemoveIsoDataPath(cis_.cis_handle, direction,
                  &hci_cis_remove_datapath_callback) == HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateStopping);
        DataPathNode node = {
                             .type = REMOVE_DATA_PATH_REQ,
                             .rmv_datapath = {
                             .conn_handle =  cis_.cis_handle,
                             .data_path_direction  = direction
                             }
                            };
        cis_.datapath_queue.push_back(node);
      }
    } break;
    case CIS_DISCONNECT_REQ:
      if(BTM_BleIsoCisDisconnect(cis_.cis_handle, 0x13 ,
                                 &hci_cis_disconnect_callback) ==
                                 HCI_SUCCESS) {
        cis_.cis_sm.TransitionTo(CisStateMachine::kStateDestroying);
      }
      break;
    default:
      break;
  }
  return true;
}

class CisInterfaceImpl : public CisInterface {
 public:
   CisInterfaceImpl(CisInterfaceCallbacks* callback):
      callbacks(callback)  { }

  ~CisInterfaceImpl() override = default;

  void CleanUp () {

  }

  CigState GetCigState(const uint8_t &cig_id) override {
      return CigState::IDLE;

  }

  CisState GetCisState(const uint8_t &cig_id, uint8_t cis_id) override {
      return CisState::READY;
  }

  uint8_t GetCisCount(const uint8_t &cig_id) override {
      return 0;
  }

  IsoHciStatus CreateCig(RawAddress client_peer_bda, bool reconfig,
                         CIGConfig &cig_config,
                         std::vector<CISConfig> &cis_configs) override {
    // check if CIG already exists

    CIG *cig = GetCig(cig_config.cig_id);
    if (cig != nullptr) {

      // check if params are same for group requested
      // and for the group alredy exists
      // TODO else case retrun true
      auto it = cig->clients_list.find(client_peer_bda);
      if (it == cig->clients_list.end()) {
        cig->clients_list.insert(std::make_pair(client_peer_bda, 0x01));
        if(cig->cig_state == CigState::CREATED && callbacks) {
          callbacks->OnCigState(cig_config.cig_id, CigState::CREATED);
        }
        return ISO_HCI_SUCCESS;
      } else {
        if(!reconfig) {
          // increment the count
          it->second++;
          if(cig->cig_state == CigState::CREATED && callbacks) {
            callbacks->OnCigState(cig_config.cig_id, CigState::CREATED);
          }
          return ISO_HCI_SUCCESS;
        }
      }
    } else {
      // check if it reconfig
      if(reconfig) {
        return ISO_HCI_FAILED;
      }
    }

    // check if the CIS vector lenght is same as Cis count passed
    // in CIG confifuration
    if(cig_config.cis_count != cis_configs.size()) {
      return ISO_HCI_FAILED;
    }

    tBTM_BLE_ISO_SET_CIG_CMD_PARAM p_data;
    p_data.cig_id = cig_config.cig_id;
    memcpy(&p_data.sdu_int_s_to_m, &cig_config.sdu_interval_s_to_m,
            sizeof(p_data.sdu_int_s_to_m));

    memcpy(&p_data.sdu_int_m_to_s, &cig_config.sdu_interval_m_to_s,
            sizeof(p_data.sdu_int_m_to_s));

    p_data.slave_clock_accuracy = 0x00;
    p_data.packing = cig_config.packing;
    p_data.framing = cig_config.framing;
    p_data.max_transport_latency_m_to_s = cig_config.max_tport_latency_m_to_s;
    p_data.max_transport_latency_s_to_m = cig_config.max_tport_latency_s_to_m;
    p_data.cis_count = cig_config.cis_count;

    for (auto it = cis_configs.begin(); it != cis_configs.end();) {
      tBTM_BLE_CIS_CONFIG cis_config;
      memcpy(&cis_config, &(*it), sizeof(tBTM_BLE_CIS_CONFIG));
      p_data.cis_config.push_back(cis_config);
      it++;
    }
    p_data.p_cb = &hci_cig_param_callback;
    if(BTM_BleSetCigParam(&p_data) == HCI_SUCCESS) {
      // create new CIG and add it to the list
      if(!reconfig) {
        CIG *cig = new (CIG);
        cig_list.insert(std::make_pair(cig_config.cig_id, cig));
        cig->cig_config = cig_config;
        cig->cig_state = CigState::CREATING;

        for(uint8_t i = 0; i < cig_config.cis_count; i++)  {
          LOG(WARNING) << __func__  << "CIG_CONFIGURE_REQ";

          uint8_t direction = 0;
          if(cis_configs[i].max_sdu_m_to_s) direction |= DIR_TO_AIR;
          if(cis_configs[i].max_sdu_s_to_m) direction |= DIR_FROM_AIR;

          CIS *cis = new CIS(cig_config.cig_id, cis_configs[i].cis_id,
                         direction, callbacks);
          cis->cis_config = &cis_configs[i]; // TODO check if this works
          cig->cis_list.insert(std::make_pair(cis_configs[i].cis_id, cis));
        }

        auto it = cig->clients_list.find(client_peer_bda);
        if (it == cig->clients_list.end()) {
          cig->clients_list.insert(std::make_pair(client_peer_bda, 0x01));
        } else {
          // increment the count
          it->second++;
          LOG(WARNING) << __func__  << "count " << loghex(it->second);
        }
      } else {
        cig->cig_config = cig_config;
        cig->cig_state = CigState::CREATING;

        uint8_t i = 0;
        for (auto it = cig->cis_list.begin(); it != cig->cis_list.end();) {
          CIS *cis = it->second;
          cis->cis_config = &cis_configs[i];
          it++; i++;
        }

        auto it = cig->clients_list.find(client_peer_bda);
        if (it == cig->clients_list.end()) {
          cig->clients_list.insert(std::make_pair(client_peer_bda, 0x01));
        }
      }
      return ISO_HCI_IN_PROGRESS;
    } else {
      return ISO_HCI_FAILED;
    }
  }

  IsoHciStatus RemoveCig(RawAddress client_peer_bda, uint8_t cig_id) override {

    // check if the CIG exists
    CIG *cig = GetCig(cig_id);
    if (cig == nullptr) {
      return ISO_HCI_FAILED;
    }

    if(cig->cig_state == CigState::IDLE ||
       cig->cig_state == CigState::CREATING) {
      return ISO_HCI_FAILED;
    } else if(cig->cig_state == CigState::CREATED) {
      // check if any of the CIS are in established/streaming state
      // if so return false as it is not allowed
      if(IsCisActive(cig_id, 0xFF)) return ISO_HCI_FAILED;

      auto it = cig->clients_list.find(client_peer_bda);
      if (it == cig->clients_list.end()) {
        return ISO_HCI_FAILED;
      } else {
        // decrement the count
        it->second--;
        LOG(WARNING) << __func__  << "count " << loghex(it->second);
      }


      // check if all clients have voted off then go for CIG removal
      uint8_t vote_on_count = 0;
      for (auto it = cig->clients_list.begin();
                                it != cig->clients_list.end();) {
        vote_on_count += it->second;
        it++;
      }

      if(vote_on_count) {
        return ISO_HCI_SUCCESS;
      }

      if(BTM_BleRemoveCig(cig_id, &hci_cig_remove_param_callback)
              == HCI_SUCCESS) {
        cig->cig_state = CigState::REMOVING;
        return ISO_HCI_IN_PROGRESS;
      } else return ISO_HCI_FAILED;
    }
    return ISO_HCI_FAILED;
  }

  IsoHciStatus CreateCis(uint8_t cig_id, uint8_t cis_id, RawAddress peer_bda)
                                                         override  {
    uint32_t cur_state;
    // check if the CIG exists
    CIG *cig = GetCig(cig_id);
    if (cig == nullptr) {
      return ISO_HCI_FAILED;
    }

    if(cig->cig_state != CigState::CREATED) {
      return ISO_HCI_FAILED;
    }

    // check if CIS ID mentioned is present as part of CIG
    CIS *cis = GetCis(cig_id, cis_id);
    if (cis == nullptr) {
      return ISO_HCI_FAILED;
    }

    cur_state = cis->cis_sm.StateId();

    // check if CIS is already created or in progress
    if(cur_state == CisStateMachine::kStateEstablishing) {
      return ISO_HCI_IN_PROGRESS;
    } else if(cur_state == CisStateMachine::kStateEstablished ||
       cur_state == CisStateMachine::kStateStarting ||
       cur_state == CisStateMachine::kStateStreaming ||
       cur_state == CisStateMachine::kStateStopping ||
       cur_state == CisStateMachine::kStateBiDirStreaming) {
      return ISO_HCI_SUCCESS;
    } else if(cur_state == CisStateMachine::kStateDestroying) {
      return ISO_HCI_FAILED;
    }

    // queue it if there is pending create CIS
    if(cis_queue.size() > 1) {
      CreateCisNode param = {cig_id, cis_id, peer_bda };
      cis_queue.push_back(param);
    } else if (cis_queue.size() == 1) {
      // hand it over to the CIS module
      CreateCisNode param = {cig_id, cis_id, peer_bda };
      // check if the new request is already exists
      // as the head entry in the list
      CreateCisNode& head = cis_queue.front();
      if(head.cig_id == cig_id && head.cis_id == cis_id &&
         head.peer_bda == peer_bda) {
         if(cis->cis_sm.ProcessEvent(
                      IsoHciEvent::CIS_CREATE_REQ, &peer_bda)) {
           return ISO_HCI_IN_PROGRESS;
         } else return ISO_HCI_FAILED;
      } else {
        cis_queue.push_back(param);
      }
    } else {
      CreateCisNode param = {cig_id, cis_id, peer_bda };
      cis_queue.push_back(param);
      if(cis->cis_sm.ProcessEvent(IsoHciEvent::CIS_CREATE_REQ,
                                      &peer_bda)) {
        return ISO_HCI_IN_PROGRESS;
      } else return ISO_HCI_FAILED;
    }
    return ISO_HCI_IN_PROGRESS;
  }

  IsoHciStatus DisconnectCis(uint8_t cig_id, uint8_t cis_id,
                             uint8_t direction) override {
    LOG(ERROR) <<__func__  << " cis id" << loghex(cis_id);
    LOG(ERROR) <<__func__  << " cig id" << loghex(cig_id);

    uint32_t cur_state;
    // check if the CIG exists
    CIG *cig = GetCig(cig_id);
    if (cig == nullptr) {
      return ISO_HCI_FAILED;
    }

    if(cig->cig_state != CigState::CREATED) {
      return ISO_HCI_FAILED;
    }

    // check if CIS ID mentioned is present as part of CIG
    CIS *cis = GetCis(cig_id, cis_id);
    if (cis == nullptr) {
      return ISO_HCI_FAILED;
    }

    if(cis->disc_direction & direction) {
       // remove the direction bit form disc direciton
       cis->disc_direction &= ~direction;
    }

    if(cis->disc_direction) return ISO_HCI_SUCCESS;

    // if all directions are voted off go for CIS disconneciton
    cur_state = cis->cis_sm.StateId();

    // check if CIS is not created or in progress
    if(cur_state == CisStateMachine::kStateReady ||
       cur_state == CisStateMachine::kStateEstablishing) {
      return ISO_HCI_FAILED;
    } else if(cur_state == CisStateMachine::kStateDestroying) {
      return ISO_HCI_IN_PROGRESS;
    }

    LOG(ERROR) <<__func__  << " issued to state machine";
    // hand it over to the CIS module
    if(cis->cis_sm.ProcessEvent(
              IsoHciEvent::CIS_DISCONNECT_REQ, nullptr)) {
      return ISO_HCI_IN_PROGRESS;
    } else return ISO_HCI_FAILED;
  }

  IsoHciStatus SetupDataPath(uint8_t cig_id, uint8_t cis_id,
          uint8_t data_path_direction, uint8_t data_path_id)  override {

    LOG(ERROR) <<__func__  << " cis id" << loghex(cis_id);
    LOG(ERROR) <<__func__  << " cig id" << loghex(cig_id);

    uint32_t cur_state;
    // check if the CIG exists
    CIG *cig = GetCig(cig_id);
    if (cig == nullptr) {
      return ISO_HCI_FAILED;
    }

    if(cig->cig_state != CigState::CREATED) {
      return ISO_HCI_FAILED;
    }

    // check if CIS ID mentioned is present as part of CIG
    CIS *cis = GetCis(cig_id, cis_id);
    if (cis == nullptr) {
      return ISO_HCI_FAILED;
    }

    cur_state = cis->cis_sm.StateId();

    // check if CIS is not created or in progress
    if(cur_state == CisStateMachine::kStateReady ||
       cur_state == CisStateMachine::kStateEstablishing ||
       cur_state == CisStateMachine::kStateDestroying) {
      return ISO_HCI_FAILED;
    } else if(cur_state == CisStateMachine::kStateBiDirStreaming) {
      // return success as it is already created
      return ISO_HCI_SUCCESS;
    }

    // hand it over to the CIS module
    tIsoSetUpDataPath data_path_info;
    data_path_info.data_path_direction = data_path_direction;
    data_path_info.data_path_id = data_path_id;

    if(cis->cis_sm.ProcessEvent(
        IsoHciEvent::SETUP_DATA_PATH_REQ, &data_path_info)) {
      return ISO_HCI_IN_PROGRESS;
    } else return ISO_HCI_FAILED;
  }

  IsoHciStatus RemoveDataPath(uint8_t cig_id, uint8_t cis_id,
                      uint8_t data_path_direction) override {
    LOG(ERROR) <<__func__  << " cis id" << loghex(cis_id);
    LOG(ERROR) <<__func__  << " cig id" << loghex(cig_id);

    uint32_t cur_state;
    // check if the CIG exists
    CIG *cig = GetCig(cig_id);
    if (cig == nullptr) {
      return ISO_HCI_FAILED;
    }

    if(cig->cig_state != CigState::CREATED) {
      return ISO_HCI_FAILED;
    }

    // check if CIS ID mentioned is present as part of CIG
    CIS *cis = GetCis(cig_id, cis_id);
    if (cis == nullptr) {
      return ISO_HCI_FAILED;
    }

    cur_state = cis->cis_sm.StateId();

    // check if CIS is not created or in progress
    if(cur_state == CisStateMachine::kStateReady ||
       cur_state == CisStateMachine::kStateEstablishing ||
       cur_state == CisStateMachine::kStateDestroying ||
       cur_state == CisStateMachine::kStateEstablished) {
      return ISO_HCI_FAILED;
    }

    // hand it over to the CIS module
    if(cis->cis_sm.ProcessEvent(
           IsoHciEvent::REMOVE_DATA_PATH_REQ, &data_path_direction)) {
      return ISO_HCI_SUCCESS;
    } else return ISO_HCI_FAILED;
  }

  IsoHciStatus ProcessEvent (uint32_t event, void* p_data) {
    LOG(WARNING) << __func__  << loghex(event);
    switch (event) {
      case CIG_CONFIGURED_EVT: {
        tBTM_BLE_SET_CIG_RET_PARAM *param = (tBTM_BLE_SET_CIG_RET_PARAM *) p_data;
        auto it = cig_list.find(param->cig_id);
        if (it == cig_list.end()) {
            return ISO_HCI_FAILED;
        }

        if(!param->status) {
          uint8_t i = 0;
          CIG *cig = it->second;
          cig->cig_state = CigState::CREATED;
          for (auto it = cig->cis_list.begin(); it != cig->cis_list.end();) {
            CIS *cis = it->second;
            cis->cis_handle = *(param->conn_handle + i++);
            cis->cis_sm.Start();
            it++;
          }
          callbacks->OnCigState(param->cig_id, CigState::CREATED);
        } else {
          // delete CIG and CIS
          CIG *cig = it->second;
          cig->cig_state = CigState::IDLE;

          while (!cig->cis_list.empty()) {
            auto it = cig->cis_list.begin();
            CIS * cis = it->second;
            callbacks->OnCigState(param->cig_id, CigState::IDLE);
            cig->cis_list.erase(it);
            delete cis;
          }
          callbacks->OnCigState(param->cig_id, CigState::IDLE);
          cig_list.erase(it);
          delete cig;
        }

      } break;
      case CIG_REMOVED_EVT: {
        tBTM_BLE_SET_CIG_REMOVE_PARAM *param =
                                (tBTM_BLE_SET_CIG_REMOVE_PARAM *) p_data;
        auto it = cig_list.find(param->cig_id);
        if (it == cig_list.end()) {
            return ISO_HCI_FAILED;
        } else {
          // delete CIG and CIS
          CIG *cig = it->second;
          while (!cig->cis_list.empty()) {
            auto it = cig->cis_list.begin();
            CIS * cis = it->second;
            cig->cis_list.erase(it);
            delete cis;
          }
          cig->cig_state = CigState::IDLE;
          cig_list.erase(it);
          callbacks->OnCigState(param->cig_id, CigState::IDLE);
          delete cig;
        }
      } break;
      case CIS_STATUS_EVT: {
        // clear the first entry from cis queue and send the next
        // CIS creation request queue it if there is pending create CIS
        CreateCisNode &head = cis_queue.front();
        CIS *cis = GetCis(head.cig_id, head.cis_id);
        if(cis) {
          cis->cis_sm.ProcessEvent(IsoHciEvent::CIS_STATUS_EVT,
                                                  p_data);
        }
      } break;
      case CIS_ESTABLISHED_EVT: {
        tBTM_BLE_CIS_ESTABLISHED_EVT_PARAM *param =
                       (tBTM_BLE_CIS_ESTABLISHED_EVT_PARAM *) p_data;
        LOG(WARNING) << __func__  << " status " << loghex(param->status);
        LOG(WARNING) << __func__  << " handle " << loghex(param->connection_handle);
        CIS *cis = GetCis(param->connection_handle);
        if (cis == nullptr) {
          return ISO_HCI_FAILED;
        } else {
          cis->cis_sm.ProcessEvent(IsoHciEvent::CIS_ESTABLISHED_EVT,
                                                  p_data);
        }
        bool cis_status = false;
        cis_queue.pop_front();
        while(cis_queue.size() && !cis_status) {
          CreateCisNode &head = cis_queue.front();
          if(IsCisExists(head.cig_id, head.cis_id)) {
            IsoHciStatus hci_status =  CreateCis(head.cig_id, head.cis_id,
                                                 head.peer_bda);
            if(hci_status == ISO_HCI_SUCCESS ||
               hci_status == ISO_HCI_IN_PROGRESS) {
              cis_status = true;
            } else {
              // remove the entry
              cis_queue.pop_front();
            }
          } else {
            // remove the entry
            cis_queue.pop_front();
          }
        }
      } break;
      case CIS_DISCONNECTED_EVT: {
        tBTM_BLE_CIS_DISCONNECTED_EVT_PARAM *param =
                      (tBTM_BLE_CIS_DISCONNECTED_EVT_PARAM *) p_data;
        CIS *cis = GetCis(param->cis_handle);
        if (cis == nullptr) {
          return ISO_HCI_FAILED;
        } else {
          cis->cis_sm.ProcessEvent(IsoHciEvent::CIS_DISCONNECTED_EVT,
                                                  p_data);
        }
      } break;
      case SETUP_DATA_PATH_DONE_EVT: {
        tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *param =
                   (tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *) p_data;
        CIS *cis = GetCis(param->conn_handle);
        if (cis == nullptr) {
            return ISO_HCI_FAILED;
        } else {
          cis->cis_sm.ProcessEvent(IsoHciEvent::SETUP_DATA_PATH_DONE_EVT,
                                                  p_data);
        }
      } break;
      case REMOVE_DATA_PATH_DONE_EVT: {
        tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *param =
                   (tBTM_BLE_CIS_DATA_PATH_EVT_PARAM *) p_data;
        CIS *cis = GetCis(param->conn_handle);
        if (cis == nullptr) {
            return ISO_HCI_FAILED;
        } else {
          cis->cis_sm.ProcessEvent(IsoHciEvent::REMOVE_DATA_PATH_DONE_EVT,
                                                  p_data);
        }
      } break;
      default:
        break;
    }
    return ISO_HCI_SUCCESS;
  }

 private:
  std::map<uint8_t, CIG *> cig_list; // cig id to CIG structure
  std::list <CreateCisNode> cis_queue;
  CisInterfaceCallbacks *callbacks;
  // 0xFF will be passed for cis id in case search is for any of the
  // CIS part of that group
  bool IsCisActive(uint8_t cig_id, uint8_t cis_id)  {
    bool is_cis_active = false;
    auto it = cig_list.find(cig_id);
    if (it == cig_list.end()) {
      return is_cis_active;
    } else {
      CIG *cig = it->second;
      if(cis_id != 0XFF) {
        auto it = cig->cis_list.find(cis_id);
        if (it != cig->cis_list.end()) {
          CIS *cis = it->second;
          if((cis->cis_sm.StateId() == CisStateMachine::kStateEstablished) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateStreaming) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateStarting) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateStopping) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateBiDirStreaming)) {
            is_cis_active = true;
          }
        }
      } else {
        for (auto it : cig->cis_list) {
          CIS *cis = it.second;
          if((cis->cis_sm.StateId() == CisStateMachine::kStateEstablished) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateStreaming) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateStarting) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateStopping) ||
             (cis->cis_sm.StateId() == CisStateMachine::kStateBiDirStreaming)) {
            is_cis_active = true;
            break;
          }
        }
      }
    }
    return is_cis_active;
  }

  bool IsCisExists(uint8_t cig_id, uint8_t cis_id)  {
    bool is_cis_exists = false;
    auto it = cig_list.find(cig_id);
    if (it != cig_list.end()) {
      CIG *cig = it->second;
      auto it = cig->cis_list.find(cis_id);
      if (it != cig->cis_list.end()) {
        is_cis_exists = true;
      }
    }
    return is_cis_exists;
  }

  CIS *GetCis(uint8_t cig_id, uint8_t cis_id)  {
    auto it = cig_list.find(cig_id);
    if (it != cig_list.end()) {
      CIG *cig = it->second;
      auto it = cig->cis_list.find(cis_id);
      if (it != cig->cis_list.end()) {
        return it->second;
      }
    }
    return nullptr;
  }

  CIG *GetCig(uint8_t cig_id)  {
    auto it = cig_list.find(cig_id);
    if (it != cig_list.end()) {
      return it->second;
    }
    return nullptr;
  }

  CIS *GetCis(uint16_t cis_handle)  {
    LOG(ERROR) <<__func__  << " cis_handle " << cis_handle;
    bool cis_found = false;
    CIS *cis = nullptr;
    for (auto it : cig_list) {
      CIG *cig = it.second;
      if(cig->cig_state == CigState::CREATED) {
        for (auto it : cig->cis_list) {
          cis = it.second;
          if(cis->cis_handle == cis_handle) {
            cis_found = true;
            break;
          }
        }
      }
      if(cis_found) return cis;
    }
    return nullptr;
  }

  // TODO to remove if there is no need
  bool IsCisEstablished(uint8_t cig_id, uint8_t cis_id) {
    bool is_cis_established = false;
    auto it = cig_list.find(cig_id);
    if (it == cig_list.end()) {
      return false;
    } else {
      CIG *cig = it->second;
      if(cis_id != 0XFF) {
        auto it = cig->cis_list.find(cis_id);
        if (it != cig->cis_list.end()) {
          CIS *cis = it->second;
          if(cis->cis_sm.StateId() == CisStateMachine::kStateEstablished) {
            is_cis_established = true;
          }
        }
      } else {
        for (auto it : cig->cis_list) {
          CIS *cis = it.second;
          if(cis->cis_sm.StateId() == CisStateMachine::kStateEstablished) {
            is_cis_established = true;
            break;
          }
        }
      }
    }
    return is_cis_established;
  }

  // TODO to remove if there is no need
  bool IsCisStreaming(uint8_t cig_id, uint8_t cis_id)  {
    bool is_cis_streaming = false;
    auto it = cig_list.find(cig_id);
    if (it == cig_list.end()) {
      return false;
    } else {
      CIG *cig = it->second;
      if(cis_id != 0XFF) {
        auto it = cig->cis_list.find(cis_id);
        if (it != cig->cis_list.end()) {
          CIS *cis = it->second;
          if(cis->cis_sm.StateId() == CisStateMachine::kStateStreaming ||
             cis->cis_sm.StateId() == CisStateMachine::kStateBiDirStreaming) {
            is_cis_streaming = true;
          }
        }
      } else {
        for (auto it : cig->cis_list) {
          CIS *cis = it.second;
          if(cis->cis_sm.StateId() == CisStateMachine::kStateStreaming ||
             cis->cis_sm.StateId() == CisStateMachine::kStateBiDirStreaming) {
            is_cis_streaming = true;
            break;
          }
        }
      }
    }
    return is_cis_streaming;
  }
};

void CisInterface::Initialize(
                   CisInterfaceCallbacks* callbacks) {
  if (instance) {
    LOG(ERROR) << "Already initialized!";
  } else {
    instance = new CisInterfaceImpl(callbacks);
  }
}

void CisInterface::CleanUp() {

  CisInterfaceImpl* ptr = instance;
  instance = nullptr;
  ptr->CleanUp();
  delete ptr;
}

CisInterface* CisInterface::Get() {
  CHECK(instance);
  return instance;
}

static void hci_cig_param_callback(tBTM_BLE_SET_CIG_RET_PARAM *param) {
  if (instance) {
    instance->ProcessEvent(IsoHciEvent::CIG_CONFIGURED_EVT, param);
  }
}
static void hci_cig_remove_param_callback(uint8_t status, uint8_t cig_id) {
  tBTM_BLE_SET_CIG_REMOVE_PARAM param = { .status = status,
                                          .cig_id = cig_id };
  if (instance) {
    instance->ProcessEvent(IsoHciEvent::CIG_REMOVED_EVT, &param);
  }
}

static void hci_cis_create_status_callback ( uint8_t status) {
  if (instance) {
    instance->ProcessEvent(IsoHciEvent::CIS_STATUS_EVT, &status);
  }
}

static void hci_cis_create_callback (tBTM_BLE_CIS_ESTABLISHED_EVT_PARAM *param) {
  if (instance) {
    instance->ProcessEvent(IsoHciEvent::CIS_ESTABLISHED_EVT, param);
  }
}

static void hci_cis_setup_datapath_callback ( uint8_t status,
                            uint16_t conn_handle) {
  tBTM_BLE_CIS_DATA_PATH_EVT_PARAM param = { .status = status,
                                             .conn_handle = conn_handle };
  if (instance) {
    instance->ProcessEvent(IsoHciEvent::SETUP_DATA_PATH_DONE_EVT, &param);
  }
}

static void hci_cis_disconnect_callback ( uint8_t status, uint16_t cis_handle,
                                          uint8_t reason) {
  tBTM_BLE_CIS_DISCONNECTED_EVT_PARAM param = { .status = status,
                                                .cis_handle = cis_handle,
                                                .reason = reason
                                             };
  if (instance) {
    instance->ProcessEvent(IsoHciEvent::CIS_DISCONNECTED_EVT, &param);
  }
}

static void hci_cis_remove_datapath_callback ( uint8_t status,
                                              uint16_t conn_handle) {
  tBTM_BLE_CIS_DATA_PATH_EVT_PARAM param = { .status = status,
                                             .conn_handle = conn_handle };
  if (instance) {
    instance->ProcessEvent(IsoHciEvent::REMOVE_DATA_PATH_DONE_EVT, &param);
  }
}

}  // namespace ucast
}  // namespace bap
}  // namespace bluetooth
