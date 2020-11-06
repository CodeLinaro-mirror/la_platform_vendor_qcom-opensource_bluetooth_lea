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

#pragma once

#include <string>

#include "stack/include/bt_types.h"

namespace bluetooth {
namespace bap {
namespace cis {


constexpr uint8_t  DIR_TO_AIR    = 0x1 << 0;
constexpr uint8_t  DIR_FROM_AIR  = 0x1 << 1;

typedef uint8_t sdu_interval_t[3];

enum class CisState {
  INVALID = 0,
  READY,
  DESTROYING,
  ESTABLISHING,
  ESTABLISHED,
  STARTING,
  STREAMING,
  STOPPING,
};

enum class CigState {
  INVALID = 0,
  IDLE,
  CREATING,
  CREATED,
  REMOVING
};

struct CISConfig {
  uint8_t cis_id;
  uint16_t max_sdu_m_to_s;
  uint16_t max_sdu_s_to_m;
  uint8_t phy_m_to_s;
  uint8_t phy_s_to_m;
  uint8_t rtn_m_to_s;
  uint8_t rtn_s_to_m;
};

struct CIGConfig {
  uint8_t cig_id;
  uint8_t cis_count;
  uint8_t packing;
  uint8_t framing;
  uint16_t max_tport_latency_m_to_s;
  uint16_t max_tport_latency_s_to_m;
  sdu_interval_t sdu_interval_m_to_s;
  sdu_interval_t sdu_interval_s_to_m;
};

enum IsoHciStatus {
  ISO_HCI_SUCCESS = 0,
  ISO_HCI_FAILED,
  ISO_HCI_IN_PROGRESS
};

class CisInterfaceCallbacks {
 public:
  virtual ~CisInterfaceCallbacks() = default;

  /** Callback for connection state change */
  virtual void OnCigState(uint8_t cig_id, CigState state) = 0;

  virtual void OnCisState(uint8_t cig_id, uint8_t cis_id,
                          uint8_t direction, CisState state) = 0;
};

class CisInterface {
 public:
  virtual ~CisInterface() = default;

  static void Initialize(CisInterfaceCallbacks* callbacks);
  static void CleanUp();
  static CisInterface* Get();

  virtual CigState GetCigState(const uint8_t &cig_id);

  virtual CisState GetCisState(const uint8_t &cig_id, uint8_t cis_id);

  virtual uint8_t GetCisCount(const uint8_t &cig_id) = 0;

  virtual IsoHciStatus CreateCig(RawAddress client_peer_bda,
                         bool reconfig,
                         CIGConfig &cig_config,
                         std::vector<CISConfig> &cis_configs) = 0;

  virtual IsoHciStatus RemoveCig(RawAddress peer_bda,
                                 uint8_t cig_id) = 0;

  virtual IsoHciStatus CreateCis(uint8_t cig_id, uint8_t cis_id,
                                 RawAddress peer_bda) = 0;

  virtual IsoHciStatus DisconnectCis(uint8_t cig_id, uint8_t cis_id,
                                     uint8_t direction) = 0;

  virtual IsoHciStatus SetupDataPath(uint8_t cig_id, uint8_t cis_id,
                                     uint8_t direction,
                                     uint8_t path_id) = 0;

  virtual IsoHciStatus RemoveDataPath(uint8_t cig_id, uint8_t cis_id,
                              uint8_t direction) = 0;
};

}  // namespace ucast
}  // namespace bap
}  // namespace bluetooth
