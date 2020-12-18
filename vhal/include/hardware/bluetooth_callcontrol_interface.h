/*
 *Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 *Not a contribution
 */

/*
 * Copyright 2017 The Android Open Source Project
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

#include "bluetooth_callcontrol_callbacks.h"
#include <hardware/bluetooth.h>

#define BT_PROFILE_CC_ID "cc_server"

namespace bluetooth {
namespace call_control {

typedef struct {
    unsigned char index;
    unsigned char call_state;
    unsigned char call_flags;
    char* call_uri;
} call_state_t;
/**
 * Programming interface for CCS/GTBS profiles in the Fluoride stack
 * Thread-safe
 */
class CallControllerInterface {
 public:
  virtual ~CallControllerInterface() = default;
  /**
   * Initialize the CCS/GTBS Interface
   *
   * @param callbacks callbacks for the user of the native stack
   * @param max_ccs_clients maximum number of CCS/GTBS clients
   * @param inband_ringing_enabled whether inband ringtone is enabled
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t Init(CallControllerCallbacks* callbacks, Uuid uuid, int max_ccs_clients,
                           bool inband_ringing_enabled) = 0;
  /**
   * Updates telephony bearer name
   *
   * @param operator_str bearer name of provider
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t updateBearerName(uint8_t* operator_str) = 0;

  /**
   * Updates the bearer Technogly type
   *
   * @param bearer_tech bearer technology type of provider
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t updateBearerTechnology(int bearer_tech) = 0;

  /**
   * Updates telephony network bearers supported
   *
   * @param supportedBearers supported bearers list
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t updateSupportedBearerList(uint8_t* supportedBearers) = 0;

  virtual bt_status_t  CallControlOptionalOpSUpported(int feature) = 0;

  /**
   * Update network signal strength
   *
   * @param signal level
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t updateSignalStatus(int signal) = 0;

  /**
   * Update status flag for GTBS
   *
   * @param bd_addr remote device address
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t updateStatusFlags(uint8_t status_flag) = 0;

  /**
   * Update Content control for GTBS/CCS
   *
   * @param ccid content control Id for GTBS/CCS
   * @return BT_STATUS_SUCCESS on success
   */
  virtual void ContentControlId(uint32_t ccid) = 0;

  /**
   * Update the Call State of CCS
   *
   * @param index index of the call
   * @param calState state of given call Index
   * @param flags for given call index
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t CallState(int index, int callState, int flags) = 0;

  /**
   * Response for Call control Operation initiated
   *
   * @param op Operation for which response is sent
   * @param index index of call for operation
   * @param status status of the operation performed
   * @return BT_STATUS_SUCCESS on success
   */
  virtual bt_status_t callControlResponse(uint8_t op, uint8_t index, uint32_t status) = 0;

  /**
   * Set the current active device for GTBS/CCS
   *
   * @param active_device_addr remote device address
   */
  virtual void SetActiveDevice(const RawAddress& address, int set_id) = 0;

  /**
   * Disconnect GTBS/CTS profile for remote
   * @param address remote device address
   */
  virtual void Disconnect(const RawAddress& address) = 0;
   /**
   * Closes the GTBS/CCS interface.
   */
  virtual void Cleanup() = 0;
};

}  // namespace call_control
}  // namespace bluetooth
