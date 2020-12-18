/*
 * Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 * Not a contribution
 */

/*
 * Copyright 2018 The Android Open Source Project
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

/* CC Interface */
#define LOG_TAG "bt_btif_cc"

#include "bt_target.h"
#include "bta_closure_api.h"
#include "btif_common.h"
#include "btif_storage.h"
#include "bta_cc_api.h"

#include <base/at_exit.h>
#include <base/bind.h>
#include <base/threading/thread.h>
#include <base/callback.h>
#include <hardware/bluetooth.h>
#include <hardware/bluetooth_callcontrol_callbacks.h>
#include <hardware/bluetooth_callcontrol_interface.h>

using base::Bind;
using base::Unretained;
using base::Owned;
using bluetooth::Uuid;
using std::vector;

using base::Unretained;
using bluetooth::call_control::CallControllerInterface;
using bluetooth::call_control::CallControllerCallbacks;

namespace {
class CallControllerInterfaceImpl;
std::unique_ptr<CallControllerInterface> CallControllerInstance;

class CallControllerInterfaceImpl
  : public CallControllerInterface, public CallControllerCallbacks {
  ~CallControllerInterfaceImpl() = default;


 bt_status_t Init(CallControllerCallbacks* callbacks, Uuid uuid, int max_ccs_clients,
                              bool inband_ringing_enabled) override {

    LOG(INFO) << __func__ ;
    this->callbacks = callbacks;
    do_in_bta_thread(FROM_HERE,Bind(&CallController::Initialize,
           this, uuid,max_ccs_clients, inband_ringing_enabled));
    return BT_STATUS_SUCCESS;
 }

 bt_status_t updateBearerName(uint8_t* operator_str) {

    LOG(INFO) << __func__ << ": bearer name " << operator_str;
    do_in_bta_thread(FROM_HERE,Bind(&CallController::BearerInfoName,
              Unretained(CallController::Get()), operator_str));
    return BT_STATUS_SUCCESS;
 }

 void Cleanup() {
   LOG(INFO) << __func__ ;
   do_in_bta_thread(FROM_HERE,Bind(&CallController::CleanUp));
 }

bt_status_t updateBearerTechnology(int bearer_tech) {

  LOG(INFO) << __func__ << ": updateBearerTechnology  " << bearer_tech;
  do_in_bta_thread(FROM_HERE,Bind(&CallController::updateBearerTechnology,
                Unretained(CallController::Get()), bearer_tech));
  return BT_STATUS_SUCCESS;
}

bt_status_t  updateSupportedBearerList(uint8_t* supportedbearer_list) {

 LOG(INFO) << __func__ << ": updateSupportedBearerList ";
 do_in_bta_thread(FROM_HERE,Bind(&CallController::updateSupportedBearerList,
       Unretained(CallController::Get()), supportedbearer_list));
 return BT_STATUS_SUCCESS;

}
bt_status_t updateStatusFlags(uint8_t status_flag) {
  LOG(INFO) << __func__ << ": UpdateStatusFlags";
  do_in_bta_thread(FROM_HERE,Bind(&CallController::updateStatusFlags,
            Unretained(CallController::Get()), status_flag));
  return BT_STATUS_SUCCESS;
}

bt_status_t updateSignalStatus(int signal) {

 LOG(INFO) << __func__ << ": updateSignalStatus";
 do_in_bta_thread(FROM_HERE,Bind(&CallController::updateBearerSignalStrength,
           Unretained(CallController::Get()), signal));
 return BT_STATUS_SUCCESS;

}

bt_status_t CallControlOptionalOpSUpported(int feature) {

 LOG(INFO) << __func__ << ": CallControlOptionalOpSUpported";
 do_in_bta_thread(FROM_HERE,Bind(&CallController::CallControlOptionalOpSUpported,
           Unretained(CallController::Get()), feature));
 return BT_STATUS_SUCCESS;
}

bt_status_t CallState(int index, int callState, int flags) {

 LOG(INFO) << __func__ << ": CallState";
 do_in_bta_thread(FROM_HERE,Bind(&CallController::CallState,
           Unretained(CallController::Get()), index, callState, flags));
 return BT_STATUS_SUCCESS;

}

void Disconnect(const RawAddress& address) {

 LOG(INFO) << __func__ << ": Disconnect";
 do_in_bta_thread(FROM_HERE,Bind(&CallController::Disconnect,
           Unretained(CallController::Get()), address));
 return;

}

void ContentControlId(uint32_t ccid) {
  LOG(INFO) << __func__ << ": ccid" << ccid;
  do_in_bta_thread(FROM_HERE,
     Bind(&CallController::ContentControlId, Unretained(CallController::Get()), ccid));
}

bt_status_t callControlResponse(uint8_t op, uint8_t index,  uint32_t status) {

 LOG(INFO) << __func__ << ": updateSignalStatus";
 do_in_bta_thread(FROM_HERE,Bind(&CallController::callControlResponse,
       Unretained(CallController::Get()), op, index, status));
 return BT_STATUS_SUCCESS;
}

void SetActiveDevice(const RawAddress& address, int set_id) override {
    LOG(INFO) << __func__ << ": set_id" << set_id<< ": device"<< address;
    do_in_bta_thread(FROM_HERE,
          Bind(&CallController::SetActiveDevice, Unretained(CallController::Get()), address, set_id));
}

void ConnectionStateCallback(uint8_t state, const RawAddress& address) override {

 LOG(INFO) << __func__ << ": device=" << address << " state=" << state;
    do_in_jni_thread(FROM_HERE, Bind(&CallControllerCallbacks::ConnectionStateCallback,
            Unretained(callbacks), state, address));

}

void CallControlCallback(uint8_t op, uint8_t indicies, char*  uri, const RawAddress& address) override {

  LOG(INFO) << __func__ << ": device=" << address << " operation=" << op;
  do_in_jni_thread(FROM_HERE, Bind(&CallControllerCallbacks::CallControlCallback,
             Unretained(callbacks), op, indicies, uri, address));
}

 private:
   CallControllerCallbacks* callbacks;
  };
}//namespace

const CallControllerInterface* btif_cc_server_get_interface(void) {
   LOG(INFO) << __func__;
   if (!CallControllerInstance)
     CallControllerInstance.reset(new CallControllerInterfaceImpl());
   return CallControllerInstance.get();
}
