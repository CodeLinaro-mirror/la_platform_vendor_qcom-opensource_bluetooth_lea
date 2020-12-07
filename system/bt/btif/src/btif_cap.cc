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

#define LOG_TAG "btif_cap"

#include "btif_cap.h"

#include <base/bind.h>
#include <base/bind_helpers.h>
#include <base/logging.h>
#include <base/strings/stringprintf.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>

#include <map>
#include <future>
#include "bta_closure_api.h"
#include "btif_storage.h"

#include <hardware/bluetooth.h>
#include <hardware/bt_cap.h>
#include "audio_hal_interface/a2dp_encoding.h"
#include "bt_common.h"
#include "bt_utils.h"
#include "bta/include/bta_api.h"
#include "btif/include/btif_a2dp_source.h"
#include "btif_common.h"
#include <base/callback.h>
#include "audio_a2dp_hw/include/audio_a2dp_hw.h"
#include "btif_av_co.h"//
#include "btif_util.h"
#include "btu.h"
#include "common/state_machine.h"
#include "osi/include/allocator.h"
#include "osi/include/osi.h"
#include "osi/include/properties.h"
#include "btif/include/btif_bap_config.h"
#include "btif/include/btif_bap_uclient.h"
#include "bta_bap_uclient_api.h"
#include "btif_bap_codec_utils.h"
#include "bta/include/bta_csip_api.h"
#include <base/threading/thread.h>
#include "osi/include/thread.h"
#include <pthread.h>
#include "bta_api.h"
#include <hardware/bt_pacs_client.h>
#include "btif/include/btif_tmap.h"
#include "btif/include/btif_cap_source.h"

/*****************************************************************************
 *  Constants & Macros
 *****************************************************************************/
static const std::string kBtifCapServiceName = "Common Audio Profile";

static constexpr int kDefaultMaxConnectedAudioDevices = 5;
using bluetooth::bap::ucast::UcastClientInterface;
using bluetooth::bap::ucast::UcastClientCallbacks;
using bluetooth::bap::ucast::UcastClient;
using bluetooth::bap::ucast::StreamState;
using bluetooth::bap::ucast::StreamConnect;
using bluetooth::bap::ucast::StreamType;


using bluetooth::bap::pacs::CodecIndex;
using bluetooth::bap::pacs::CodecPriority;
using bluetooth::bap::pacs::CodecSampleRate;
using bluetooth::bap::pacs::CodecBPS;
using bluetooth::bap::pacs::CodecChannelMode;
using bluetooth::bap::pacs::CodecFrameDuration;
using bluetooth::bap::ucast::CodecQosConfig;
using bluetooth::bap::ucast::StreamStateInfo;
using bluetooth::bap::ucast::StreamConfigInfo;
using bluetooth::bap::ucast::StreamReconfig;
using bluetooth::bap::cis::CISConfig;
using bluetooth::bap::cis::CISConfig;
using bluetooth::bap::pacs::CodecDirection;
using bluetooth::bap::ucast::CONTENT_TYPE_MEDIA;
using bluetooth::bap::ucast::CONTENT_TYPE_CONVERSATIONAL;
using bluetooth::bap::ucast::CONTENT_TYPE_UNSPECIFIED;
using bluetooth::bap::ucast::ASE_DIRECTION_SRC;
using bluetooth::bap::ucast::ASE_DIRECTION_SINK;

using base::Bind;
using base::Unretained;
using base::IgnoreResult;
using bluetooth::Uuid;
extern void do_in_bta_thread(const base::Location& from_here,
                             const base::Closure& task);

/*****************************************************************************
 *  Local type definitions
 *****************************************************************************/

class BtifCsipEvent {
 public:
  BtifCsipEvent(uint32_t event, const void* p_data, size_t data_length);
  BtifCsipEvent(const BtifCsipEvent& other);
  BtifCsipEvent() = delete;
  ~BtifCsipEvent();
  BtifCsipEvent& operator=(const BtifCsipEvent& other);

  uint32_t Event() const { return event_; }
  void* Data() const { return data_; }
  size_t DataLength() const { return data_length_; }
  std::string ToString() const;
  static std::string EventName(uint32_t event);

 private:
  void DeepCopy(uint32_t event, const void* p_data, size_t data_length);
  void DeepFree();

  uint32_t event_;
  void* data_;
  size_t data_length_;
};

class BtifCapEvent {
 public:
  BtifCapEvent(uint32_t event, const void* p_data, size_t data_length);
  BtifCapEvent(const BtifCapEvent& other);
  BtifCapEvent() = delete;
  ~BtifCapEvent();
  BtifCapEvent& operator=(const BtifCapEvent& other);

  uint32_t Event() const { return event_; }
  void* Data() const { return data_; }
  size_t DataLength() const { return data_length_; }
  std::string ToString() const;
  static std::string EventName(uint32_t event);

 private:
  void DeepCopy(uint32_t event, const void* p_data, size_t data_length);
  void DeepFree();

  uint32_t event_;
  void* data_;
  size_t data_length_;
};

class BtifCapPeer;

// Should not need dedicated Suspend state as actual actions are no
// different than Open state. Suspend flags are needed however to prevent
// media task from trying to restart stream during remote Suspend or while
// we are in the process of a local Suspend.
class BtifCapStateMachine : public bluetooth::common::StateMachine {
 public:
  enum {
    kStateIdle,            // CAP state disconnected
    kStateOpening,         // CAP state connecting
    kStateOpened,          // CAP state connected
    kStateStarted,         // CAP state streaming
    kStateReconfiguring,   // CAP state reconfiguring
    kStateClosing,         // CAP state disconnecting
  };

  class StateIdle : public State {
   public:
    StateIdle(BtifCapStateMachine& sm)
        : State(sm, kStateIdle), peer_(sm.Peer()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    BtifCapPeer& peer_;
  };

  class StateOpening : public State {
   public:
    StateOpening(BtifCapStateMachine& sm)
        : State(sm, kStateOpening), peer_(sm.Peer()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    BtifCapPeer& peer_;
  };

  class StateOpened : public State {
   public:
    StateOpened(BtifCapStateMachine& sm)
        : State(sm, kStateOpened), peer_(sm.Peer()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    BtifCapPeer& peer_;
  };

  class StateStarted : public State {
   public:
    StateStarted(BtifCapStateMachine& sm)
        : State(sm, kStateStarted), peer_(sm.Peer()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    BtifCapPeer& peer_;
  };

  class StateReconfiguring : public State {
   public:
    StateReconfiguring(BtifCapStateMachine& sm)
        : State(sm, kStateReconfiguring), peer_(sm.Peer()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    BtifCapPeer& peer_;
  };

  class StateClosing : public State {
   public:
    StateClosing(BtifCapStateMachine& sm)
        : State(sm, kStateClosing), peer_(sm.Peer()) {}
    void OnEnter() override;
    void OnExit() override;
    bool ProcessEvent(uint32_t event, void* p_data) override;

   private:
    BtifCapPeer& peer_;
  };

  BtifCapStateMachine(BtifCapPeer& btif_cap_peer) : peer_(btif_cap_peer) {
    state_idle_ = new StateIdle(*this);
    state_opening_ = new StateOpening(*this);
    state_opened_ = new StateOpened(*this);
    state_started_ = new StateStarted(*this);
    state_reconfiguring_ = new StateReconfiguring(*this);
    state_closing_ = new StateClosing(*this);

    AddState(state_idle_);
    AddState(state_opening_);
    AddState(state_opened_);
    AddState(state_started_);
    AddState(state_reconfiguring_);
    AddState(state_closing_);
    SetInitialState(state_idle_);
  }

  BtifCapPeer& Peer() { return peer_; }

 private:
  BtifCapPeer& peer_;
  StateIdle* state_idle_;
  StateOpening* state_opening_;
  StateOpened* state_opened_;
  StateStarted* state_started_;
  StateReconfiguring* state_reconfiguring_;
  StateClosing* state_closing_;
};

class BtifCapPeer {
 public:
  enum {
    kFlagPendingLocalSuspend = 0x1,
    kFlagRemoteSuspend = 0x2,
    kFlagPendingStart = 0x4,
    kFlagPendingStop = 0x8,
  };

  static constexpr uint64_t  kTimeoutLockReleaseMs = 5 * 1000;

  BtifCapPeer(const RawAddress& peer_address, uint8_t peer_sep,
                   uint8_t peer_id, uint8_t set_id);
  ~BtifCapPeer();

  bt_status_t Init();
  void Cleanup();

  /**
   * Check whether the peer can be deleted.
   *
   * @return true if the pair can be deleted, otherwise false
   */
  bool CanBeDeleted() const;

  bool IsPeerActiveForMusic() const {
    return (SetId() == MusicActiveSetId());
  }
  bool IsPeerActiveForVoice() const {
    return (SetId() == VoiceActiveSetId());
  }

  bool IsAcceptor() const { return (peer_sep_ == CAP_TSEP_SNK); }

  const RawAddress& MusicActivePeerAddress() const;
  const RawAddress& VoiceActivePeerAddress() const;
  uint8_t MusicActiveSetId() const;
  uint8_t VoiceActiveSetId() const;

  const RawAddress& PeerAddress() const { return peer_address_; }

  void SetContextType(int contextType) { context_type_ = contextType; }
  uint16_t GetContextType() { return context_type_; }

  void SetProfileType(int profileType) { profile_type_ = profileType; }
  uint16_t GetProfileType() {return profile_type_;}

  void SetPrefContextType(int preferredContext) {preferred_context_ = preferredContext;};
  uint16_t GetPrefContextType() {return preferred_context_;}

  void set_peer_media_codec_config(CodecConfig &codec_config) {
      peer_media_codec_config = codec_config;
  }
  CodecConfig get_peer_media_codec_config() {return peer_media_codec_config;}

  void set_peer_media_qos_config(QosConfig &qos_config) {peer_media_qos_config = qos_config;}
  QosConfig get_peer_media_qos_config() {return peer_media_qos_config;}

  void set_peer_media_codec_qos_config(CodecQosConfig &codec_qos_config) {
      peer_media_codec_qos_config = codec_qos_config;}
  CodecQosConfig get_peer_media_codec_qos_config() {return peer_media_codec_qos_config;}

  void set_peer_voice_codec_config(CodecConfig &codec_config) {
      peer_voice_codec_config = codec_config;
  }
  CodecConfig get_peer_voice_codec_config() {return peer_voice_codec_config;}

  void set_peer_voice_qos_config(QosConfig &qos_config) {peer_voice_qos_config = qos_config;}
  QosConfig get_peer_voice_qos_config() {return peer_voice_qos_config;}

  void set_peer_voice_codec_qos_config(CodecQosConfig &codec_qos_config) {
      peer_voice_codec_qos_config = codec_qos_config;}
  CodecQosConfig get_peer_voice_codec_qos_config() {return peer_voice_codec_qos_config;}

  uint8_t PeerId() const { return peer_id_; }
  uint8_t SetId() const { return set_id_; }

  BtifCapStateMachine& StateMachine() { return state_machine_; }
  const BtifCapStateMachine& StateMachine() const { return state_machine_; }

  bool IsConnected() const;
  bool IsStreaming() const;
  bool CheckFlags(uint8_t bitflags_mask) const {
    return ((flags_ & bitflags_mask) != 0);
  }

  /**
   * Set only the flags as specified by the bitflags mask.
   *
   * @param bitflags_mask the bitflags to set
   */
  void SetFlags(uint8_t bitflags_mask) { flags_ |= bitflags_mask; }

  /**
   * Clear only the flags as specified by the bitflags mask.
   *
   * @param bitflags_mask the bitflags to clear
   */
  void ClearFlags(uint8_t bitflags_mask) { flags_ &= ~bitflags_mask; }

  /**
   * Clear all flags.
   */
  void ClearAllFlags() { flags_ = 0; }

  /**
   * Get a string representation of the flags that are set.
   */
  std::string FlagsToString() const;

  bool isOutgoingConnection() const { return outgoing_connection_; }
  void SetOutgoingConnection(bool v) { outgoing_connection_ = v; }

 private:
  const RawAddress peer_address_;
  const uint8_t peer_sep_;// SEP type of peer device
  const uint8_t peer_id_;
  uint8_t set_id_;
  BtifCapStateMachine state_machine_;
  uint8_t flags_;
  bool outgoing_connection_;
  uint16_t context_type_;
  uint16_t profile_type_;
  uint16_t preferred_context_;
  CodecConfig peer_media_codec_config, peer_voice_codec_config;
  QosConfig peer_media_qos_config, peer_voice_qos_config;
  CodecQosConfig peer_media_codec_qos_config, peer_voice_codec_qos_config;
};

static void btif_cap_check_and_cancel_lock_release_timer(uint8_t setId);
bool btif_cap_request_csip_unlock(uint8_t setId);
void btif_cap_process_request(tA2DP_CTRL_CMD cmd);

void btif_cap_source_on_stopped();
void btif_cap_source_on_suspended();
void btif_cap_on_idle(void);
bool btif_cap_check_if_requested_devices_stopped();

void btif_cap_source_cleanup(void);

bt_status_t btif_cap_source_setup_codec();


class BtifCapInitiator {
 public:
  // The PeerId is used as AppId for BTA_CapRegister() purpose
  static constexpr uint8_t kPeerIdMin = 0;
  static constexpr uint8_t kPeerIdMax = BTA_CAP_NUM_STRS;
  enum {
    kFlagStatusUnknown = 0x0,
    kFlagStatusUnlocked = 0x1,
    kFlagStatusPendingLock = 0x2,
    kFlagStatusSubsetLocked = 0x4,
    kFlagStatusLocked = 0x8,
    kFlagStatusPendingUnlock = 0x10,
  };

  // cap group procedure timer

  static constexpr uint64_t kTimeoutCapGroupProcedureMs = 10 * 1000;

  BtifCapInitiator()
      : callbacks_(nullptr),
        enabled_(false),
        max_connected_peers_(kDefaultMaxConnectedAudioDevices),
        music_active_setid_(INVALID_SET_ID),
        voice_active_setid_(INVALID_SET_ID),
        csip_app_id_(0),
        is_csip_reg_(false),
        lock_flags_(0),
        music_set_lock_release_timer_(nullptr),
        voice_set_lock_release_timer_(nullptr),
        cap_group_procedure_timer_(nullptr){}
  ~BtifCapInitiator();

  bt_status_t Init(
      btcap_initiator_callbacks_t* callbacks, int max_connected_audio_devices,
      const std::vector<CodecConfig>& codec_priorities);
  void Cleanup();
  bool IsSetIdle(uint8_t setId) const;

  btcap_initiator_callbacks_t* Callbacks() { return callbacks_; }
  bool Enabled() const { return enabled_; }

  BtifCapPeer* FindPeer(const RawAddress& peer_address);
  BtifCapPeer* FindPeerByPeerId(uint8_t peer_id);
  BtifCapPeer* FindOrCreatePeer(const RawAddress& peer_address);

  /**
   * Check whether a connection to a peer is allowed.
   * The check considers the maximum number of connected peers.
   *
   * @param peer_address the peer address to connect to
   * @return true if connection is allowed, otherwise false
   */
  bool AllowedToConnect(const RawAddress& peer_address) const;
  bool IsCapIdle() const;

  bool IsOtherSetPeersIdle(const RawAddress& peer_address, uint8_t setId) const;

  alarm_t* MusicSetLockReleaseTimer() { return music_set_lock_release_timer_; }
  alarm_t* VoiceSetLockReleaseTimer() { return voice_set_lock_release_timer_; }
  alarm_t* CapGroupProcedureTimer() { return cap_group_procedure_timer_; }

  /**
   * Delete a peer.
   *
   * @param peer_address the peer to delete
   * @return true on success, otherwise false
   */
  bool DeletePeer(const RawAddress& peer_address);

  /**
   * Delete all peers that have transitioned to Idle state and can be deleted.
   * If a peer was just created/initialized, then it cannot be deleted yet.
   */
  void DeleteIdlePeers();

  /**
   * Get the active peer.
   *
   * @return the active peer
   */
  const RawAddress& MusicActivePeer() const { return music_active_peer_; }

  const RawAddress& VoiceActivePeer() const { return voice_active_peer_; }

  uint8_t MusicActiveCSetId() const { return music_active_setid_; }
  uint8_t VoiceActiveCSetId() const         { return voice_active_setid_; }

  void SetCsipAppId(uint8_t csip_app_id) { csip_app_id_ = csip_app_id; }
  uint8_t GetCsipAppId()       const { return csip_app_id_; }

  void SetCsipRegistration(bool is_csip_reg) { is_csip_reg_ = is_csip_reg; }
  bool IsCsipRegistered() const { return is_csip_reg_;}

  void SetMusicActiveGroupStarted(bool flag) { is_music_active_set_started_ = flag; }
  bool IsMusicActiveGroupStarted () { return is_music_active_set_started_; }

  void SetOrUpdateGroupLockStatus(uint8_t set_id, int lock_status) {
    std::map<uint8_t, int>::iterator p = set_lock_status_.find(set_id);
    if (p == set_lock_status_.end()) {
      set_lock_status_.insert(std::make_pair(set_id, lock_status));
    } else {
      set_lock_status_.erase(set_id);
      set_lock_status_.insert(std::make_pair(set_id, lock_status));
    }
  }

  int GetGroupLockStatus(uint8_t set_id) {
    auto it = set_lock_status_.find(set_id);
    if (it != set_lock_status_.end()) return it->second;
    return kFlagStatusUnknown;
  }

  bool CheckLockFlags(uint8_t bitlockflags_mask) const {
    return ((lock_flags_ & bitlockflags_mask) != 0);
  }

    /**
     * Set only the flags as specified by the bitflags mask.
     *
     * @param bitflags_mask the bitflags to set
     */
  void SetLockFlags(uint8_t bitlockflags_mask) { lock_flags_ |= bitlockflags_mask;}
    /**
     * Clear only the flags as specified by the bitflags mask.
     *
     * @param bitflags_mask the bitflags to clear
     */
  void ClearLockFlags(uint8_t bitlockflags_mask) { lock_flags_ &= ~bitlockflags_mask;}
    /**
     * Clear all flags.
     */
  void ClearAllLockFlags() { lock_flags_ = 0;}
    /**
     * Get a string representation of the flags that are set.
     */
  std::string LockFlagsToString() const;

  /**
   * Set the active peer.
   *
   * @param peer_address the active peer address or RawAddress::kEmpty to
   * reset the active peer
   * @return true on success, otherwise false
   */

  bool SetCapActivePeer(const RawAddress& peer_address, uint16_t contextType,
                     std::promise<void> peer_ready_promise) {
    LOG(INFO) << __PRETTY_FUNCTION__ << ": peer: " << peer_address;

    RawAddress set_address = peer_address;// for stereo LEA set_address = peer_address
    BTIF_TRACE_DEBUG("%s address byte BDA:%02x", __func__,set_address.address[5]);
    if (contextType == CONTEXT_TYPE_MUSIC) {
      if (music_active_peer_ == set_address) {
        peer_ready_promise.set_value();
        return true;  // Nothing has changed
      }
      if (set_address.IsEmpty()) {
        BTIF_TRACE_EVENT("%s: set address is empty, shutdown the Cap initiator",
                         __func__);
        btif_cap_check_and_cancel_lock_release_timer(music_active_setid_);
        if ((GetGroupLockStatus(music_active_setid_) == BtifCapInitiator::kFlagStatusLocked) ||
            (GetGroupLockStatus(music_active_setid_) == BtifCapInitiator::kFlagStatusSubsetLocked)) {
          if (!btif_cap_request_csip_unlock(music_active_setid_)) {
            BTIF_TRACE_ERROR("%s: error unlocking", __func__);
          }
        }
        btif_cap_source_end_session(music_active_peer_);
        music_active_peer_ = set_address;
        peer_ready_promise.set_value();
        return true;
      }

      btif_cap_check_and_cancel_lock_release_timer(music_active_setid_);
      if ((GetGroupLockStatus(music_active_setid_) == BtifCapInitiator::kFlagStatusLocked) ||
          (GetGroupLockStatus(music_active_setid_) == BtifCapInitiator::kFlagStatusSubsetLocked)) {
        if (!btif_cap_request_csip_unlock(music_active_setid_)) {
          BTIF_TRACE_ERROR("%s: error unlocking", __func__);
        }
      }

      if (!btif_cap_source_restart_session(music_active_peer_, set_address)) {
        // cannot set promise but need to be handled within restart_session
        return false;
      }
      music_active_peer_ = set_address;
      music_active_setid_ = set_address.address[5]; //TODO: enable when group bd address concept comes
      return true;
    } else if (contextType == CONTEXT_TYPE_VOICE) {
      if (voice_active_peer_ == set_address) {
        return true;  // Nothing has changed
      }
      if (set_address.IsEmpty()) {
        BTIF_TRACE_EVENT("%s: peer address is empty, shutdown the cap initiator",
                         __func__);
        voice_active_peer_ = set_address;
        return true;
      }

      voice_active_peer_ = set_address;
      voice_active_setid_ = set_address.address[5];
      return true;
    } else {
      return true;
    }
  }

void btif_cap_initiator_encoder_user_config_update_req(
    const RawAddress& peer_addr,
    const std::vector<CodecConfig>& codec_user_preferences,
    std::promise<void> peer_ready_promise);


  /**
   * Update source codec configuration for a peer.
   *
   * @param peer_address the address of the peer to update
   * @param codec_preferences the updated codec preferences
   */
  void UpdateCodecConfig(
      const RawAddress& peer_address,
      const std::vector<CodecConfig>& codec_preferences,
      int contextType,
      int profiletype,
      std::promise<void> peer_ready_promise) {
    // Restart the session if the codec for the active peer is updated
    if (!peer_address.IsEmpty() && music_active_peer_ == peer_address) {
      btif_cap_source_end_session(music_active_peer_);
    }

    btif_cap_initiator_encoder_user_config_update_req(
        peer_address, codec_preferences, std::move(peer_ready_promise));
  }

  const std::map<RawAddress, BtifCapPeer*>& Peers() const { return peers_; }
 // const std::map<uint8_t, BtifCapPeer*>& SetPeers() const { return set_peers_; }

  std::vector<RawAddress> locked_devices;
 private:
  void CleanupAllPeers();

  btcap_initiator_callbacks_t* callbacks_;
  bool enabled_;
  int max_connected_peers_;

  RawAddress music_active_peer_;
  RawAddress voice_active_peer_;
  uint8_t music_active_setid_;
  uint8_t voice_active_setid_;
  uint8_t music_active_set_locked_dev_count_;
  uint8_t voice_active_set_locked_dev_count_;
  bool is_music_active_set_started_;
  bool is_voice_active_set_started_;

  uint8_t csip_app_id_;
  bool is_csip_reg_;
  uint8_t lock_flags_;

  alarm_t* music_set_lock_release_timer_;
  alarm_t* voice_set_lock_release_timer_;
  alarm_t* cap_group_procedure_timer_;

  std::map<RawAddress, BtifCapPeer*> peers_;
//  std::multimap<uint8_t, BtifCapPeer*> set_peers_;
  std::map<uint8_t, int> set_lock_status_;
};


/*****************************************************************************
 *  Static variables
 *****************************************************************************/
static constexpr uint8_t kCigIdMin = 0;
static constexpr uint8_t kCigIdMax = BTA_CAP_NUM_CIGS;
std::map<RawAddress, uint8_t> cig_id_;
static BtifCapInitiator btif_cap_initiator;
std::vector<CodecConfig> unicast_codecs_capabilities;
static const CodecConfig cap_local_capability =
                           {CodecIndex::CODEC_INDEX_SOURCE_LC3,
                            CodecPriority::CODEC_PRIORITY_DEFAULT,
                            CodecSampleRate::CODEC_SAMPLE_RATE_48000,
                            CodecBPS::CODEC_BITS_PER_SAMPLE_24,
                            CodecChannelMode::CODEC_CHANNEL_MODE_STEREO, 0, 0, 0, 0};
static CodecConfig current_media_config;
static CodecConfig current_voice_config;
static CodecConfig default_config;
static bool mandatory_codec_selected = false;
static bool isReconfiguring = false;
static bt_status_t disconnect_cap_initiator(const RawAddress& peer_address,
                                            uint16_t contextType);

static bt_status_t start_stream_cap_initiator(const RawAddress& peer_address,
                                              uint16_t contextType);
static bt_status_t stop_stream_cap_initiator(const RawAddress& peer_address,
                                             uint16_t contextType);

static void btif_cap_handle_csip_status_locked(std::vector<RawAddress> addr, uint8_t setId);

static void btif_cap_initiator_dispatch_sm_event(const RawAddress& peer_address,
                                                 btif_cap_sm_event_t event);
static void btif_cap_handle_evt(uint16_t event, char* p_param);
static void btif_report_connection_state(const RawAddress& peer_address,
                                         btcap_connection_state_t state, uint16_t contextType);
static void btif_report_audio_state(const RawAddress& peer_address,
                                    btcap_audio_state_t state, uint16_t contextType);

static void btif_cap_check_and_start_lock_release_timer(uint8_t setId);

static void btif_cap_initiator_lock_release_timer_timeout(void* data);

static void btif_cap_check_and_start_group_procedure_timer(uint8_t setId);
static void btif_cap_check_and_cancel_group_procedure_timer(uint8_t setId);
static void btif_cap_initiator_group_procedure_timer_timeout(void *data);
bool FindPeerByCigId(uint8_t cig_id);
static bool SelectCodecConfig(const RawAddress& bd_addr, bool is_codec_changed);
void print_codec_parameters(CodecConfig config);
void print_qos_parameters(QosConfig qos_config);
void select_best_codec_config(const RawAddress& bd_addr, uint16_t context_type,
                              uint8_t profile_type, CodecConfig *codec_config);
static UcastClientInterface* sUcastClientInterface = nullptr;


static BtifCapPeer* btif_cap_initiator_find_peer(const RawAddress& peer_address) {
  if (btif_cap_initiator.Enabled())
    return btif_cap_initiator.FindPeer(peer_address);
  return nullptr;
}
static BtifCapPeer* btif_cap_initiator_find_music_active_peer() {
  if (btif_cap_initiator.Enabled())
    return btif_cap_initiator_find_peer(btif_cap_initiator.MusicActivePeer());

  return nullptr;
}

static BtifCapPeer* btif_cap_initiator_find_voice_active_peer() {
  if (btif_cap_initiator.Enabled())
    return btif_cap_initiator_find_peer(btif_cap_initiator.VoiceActivePeer());
  return nullptr;
}

/*****************************************************************************
 * Local helper functions
 *****************************************************************************/

const char* dump_cap_sm_event_name(btif_cap_sm_event_t event) {
  switch ((int)event) {
    CASE_RETURN_STR(BTA_CAP_DISCONNECT_EVT)
    CASE_RETURN_STR(BTA_CAP_CONNECT_EVT)
    CASE_RETURN_STR(BTA_CAP_START_EVT)
    CASE_RETURN_STR(BTA_CAP_STOP_EVT)
    CASE_RETURN_STR(BTA_CAP_RECONFIG_EVT)
    CASE_RETURN_STR(BTA_CAP_CONFIG_EVT)
    CASE_RETURN_STR(BTIF_CAP_CONNECT_REQ_EVT)
    CASE_RETURN_STR(BTIF_CAP_DISCONNECT_REQ_EVT)
    CASE_RETURN_STR(BTIF_CAP_START_STREAM_REQ_EVT)
    CASE_RETURN_STR(BTIF_CAP_STOP_STREAM_REQ_EVT)
    CASE_RETURN_STR(BTIF_CAP_SUSPEND_STREAM_REQ_EVT)
    CASE_RETURN_STR(BTIF_CAP_RECONFIG_REQ_EVT)
    default:
      return "UNKNOWN_EVENT";
  }
}

const char* dump_csip_event_name(btif_csip_sm_event_t event) {
  switch ((int)event) {
    CASE_RETURN_STR(BTA_CSIP_NEW_SET_FOUND_EVT)
    CASE_RETURN_STR(BTA_CSIP_SET_MEMBER_FOUND_EVT)
    CASE_RETURN_STR(BTA_CSIP_CONN_STATE_CHG_EVT)
    CASE_RETURN_STR(BTA_CSIP_LOCK_STATUS_CHANGED_EVT)
    CASE_RETURN_STR(BTA_CSIP_LOCK_AVAILABLE_EVT)
    CASE_RETURN_STR(BTA_CSIP_SET_SIZE_CHANGED)
    CASE_RETURN_STR(BTA_CSIP_SET_SIRK_CHANGED)
    default:
      return "UNKNOWN_EVENT";
  }
}

BtifCapEvent::BtifCapEvent(uint32_t event, const void* p_data, size_t data_length)
    : event_(event), data_(nullptr), data_length_(0) {
  DeepCopy(event, p_data, data_length);
}

BtifCapEvent::BtifCapEvent(const BtifCapEvent& other)
    : event_(0), data_(nullptr), data_length_(0) {
  *this = other;
}

BtifCapEvent& BtifCapEvent::operator=(const BtifCapEvent& other) {
  DeepFree();
  DeepCopy(other.Event(), other.Data(), other.DataLength());
  return *this;
}

BtifCapEvent::~BtifCapEvent() { DeepFree(); }

std::string BtifCapEvent::ToString() const {
  return BtifCapEvent::EventName(event_);
}

std::string BtifCapEvent::EventName(uint32_t event) {
  std::string name = dump_cap_sm_event_name((btif_cap_sm_event_t)event);
  std::stringstream ss_value;
  ss_value << "(0x" << std::hex << event << ")";
  return name + ss_value.str();
}

void BtifCapEvent::DeepCopy(uint32_t event, const void* p_data,
                           size_t data_length) {
  event_ = event;
  data_length_ = data_length;
  if (data_length == 0) {
    data_ = nullptr;
  } else {
    data_ = osi_malloc(data_length_);
    memcpy(data_, p_data, data_length);
  }
}

void BtifCapEvent::DeepFree() {
  osi_free_and_reset((void**)&data_);
  data_length_ = 0;
}

BtifCsipEvent::BtifCsipEvent(uint32_t event, const void* p_data, size_t data_length)
    : event_(event), data_(nullptr), data_length_(0) {
  DeepCopy(event, p_data, data_length);
}

BtifCsipEvent::BtifCsipEvent(const BtifCsipEvent& other)
    : event_(0), data_(nullptr), data_length_(0) {
  *this = other;
}

BtifCsipEvent& BtifCsipEvent::operator=(const BtifCsipEvent& other) {
  DeepFree();
  DeepCopy(other.Event(), other.Data(), other.DataLength());
  return *this;
}

BtifCsipEvent::~BtifCsipEvent() { DeepFree(); }

std::string BtifCsipEvent::ToString() const {
  return BtifCsipEvent::EventName(event_);
}

std::string BtifCsipEvent::EventName(uint32_t event) {
  std::string name = dump_csip_event_name((btif_csip_sm_event_t)event);
  std::stringstream ss_value;
  ss_value << "(0x" << std::hex << event << ")";
  return name + ss_value.str();
}

void BtifCsipEvent::DeepCopy(uint32_t event, const void* p_data,
                           size_t data_length) {
  event_ = event;
  data_length_ = data_length;
  if (data_length == 0) {
    data_ = nullptr;
  } else {
    data_ = osi_malloc(data_length_);
    memcpy(data_, p_data, data_length);
  }
}

void BtifCsipEvent::DeepFree() {
  osi_free_and_reset((void**)&data_);
  data_length_ = 0;
}

BtifCapPeer::BtifCapPeer(const RawAddress& peer_address, uint8_t peer_sep,
                              uint8_t peer_id, uint8_t set_id)
    : peer_address_(peer_address),
      peer_sep_(peer_sep),
      peer_id_(peer_id),
      set_id_(set_id),
      state_machine_(*this),
      flags_(0) {}

BtifCapPeer::~BtifCapPeer() { /*alarm_free(av_open_on_rc_timer_);*/ }

std::string BtifCapPeer::FlagsToString() const {
  std::string result;

  if (flags_ & BtifCapPeer::kFlagPendingLocalSuspend) {
    if (!result.empty()) result += "|";
    result += "LOCAL_SUSPEND_PENDING";
  }
  if (flags_ & BtifCapPeer::kFlagRemoteSuspend) {
    if (!result.empty()) result += "|";
    result += "REMOTE_SUSPEND";
  }
  if (flags_ & BtifCapPeer::kFlagPendingStart) {
    if (!result.empty()) result += "|";
    result += "PENDING_START";
  }
  if (flags_ & BtifCapPeer::kFlagPendingStop) {
    if (!result.empty()) result += "|";
    result += "PENDING_STOP";
  }
  if (result.empty()) result = "None";

  return base::StringPrintf("0x%x(%s)", flags_, result.c_str());
}

bt_status_t BtifCapPeer::Init() {
  state_machine_.Start();
  return BT_STATUS_SUCCESS;
}

void BtifCapPeer::Cleanup() {
  state_machine_.Quit();
}

bool BtifCapPeer::CanBeDeleted() const {
  return (
      (state_machine_.StateId() == BtifCapStateMachine::kStateIdle) &&
      (state_machine_.PreviousStateId() != BtifCapStateMachine::kStateInvalid));
}

const RawAddress& BtifCapPeer::MusicActivePeerAddress() const {
  return btif_cap_initiator.MusicActivePeer();
}
const RawAddress& BtifCapPeer::VoiceActivePeerAddress() const {
  return btif_cap_initiator.VoiceActivePeer();
}
uint8_t BtifCapPeer::MusicActiveSetId() const {
  return btif_cap_initiator.MusicActiveCSetId();
}
uint8_t BtifCapPeer::VoiceActiveSetId() const {
  return btif_cap_initiator.VoiceActiveCSetId();
}

bool BtifCapPeer::IsConnected() const {
  int state = state_machine_.StateId();
  return ((state == BtifCapStateMachine::kStateOpened) ||
          (state == BtifCapStateMachine::kStateStarted));
}

bool BtifCapPeer::IsStreaming() const {
  int state = state_machine_.StateId();
  return (state == BtifCapStateMachine::kStateStarted);
}

BtifCapInitiator::~BtifCapInitiator() {
  CleanupAllPeers();
}

void init_local_capabilities() {
  unicast_codecs_capabilities.push_back(cap_local_capability);
}

void BtifCapInitiator::Cleanup() {
  LOG_INFO(LOG_TAG, "%s", __PRETTY_FUNCTION__);
  if (!enabled_) return;

  std::promise<void> peer_ready_promise;
  /*do_in_bta_thread(
      FROM_HERE,
      Bind(base::IgnoreResult(&BtifCapInitiator::SetCapActivePeer),
           base::Unretained(&btif_cap_initiator), RawAddress::kEmpty,
           std::move(peer_ready_promise)));*/
  //do_in_main_thread(FROM_HERE, base::Bind(&btif_cap_source_cleanup));

  btif_disable_service(BTA_CAP_INITIATOR_SERVICE_ID); // CAP deregistration required?
  CleanupAllPeers();
  alarm_free(music_set_lock_release_timer_);
  music_set_lock_release_timer_ = nullptr;
  alarm_free(music_set_lock_release_timer_);
  music_set_lock_release_timer_ = nullptr;
  alarm_free(cap_group_procedure_timer_);
  cap_group_procedure_timer_ = nullptr;
  callbacks_ = nullptr;
  enabled_ = false;
  if (sUcastClientInterface != nullptr) {
    sUcastClientInterface->Cleanup();
    sUcastClientInterface = nullptr;
  }
}

BtifCapPeer* BtifCapInitiator::FindPeer(const RawAddress& peer_address) {
  auto it = peers_.find(peer_address);
  if (it != peers_.end()) return it->second;
  return nullptr;
}

BtifCapPeer* BtifCapInitiator::FindPeerByPeerId(uint8_t peer_id) {
  for (auto it : peers_) {
    BtifCapPeer* peer = it.second;
    if (peer->PeerId() == peer_id) {
      return peer;
    }
  }
  return nullptr;
}

BtifCapPeer* BtifCapInitiator::FindOrCreatePeer(const RawAddress& peer_address) {
  BTIF_TRACE_DEBUG("%s: peer_address=%s ", __PRETTY_FUNCTION__,
                   peer_address.ToString().c_str());

  BtifCapPeer* peer = FindPeer(peer_address);
  if (peer != nullptr) return peer;

  // Find next availabie Peer ID to use
  uint8_t peer_id, set_id;
  for (peer_id = kPeerIdMin; peer_id < kPeerIdMax; peer_id++) {
    if (FindPeerByPeerId(peer_id) == nullptr) break;
  }
  if (peer_id == kPeerIdMax) {
    BTIF_TRACE_ERROR(
        "%s: Cannot create peer for peer_address=%s : "
        "cannot allocate unique Peer ID",
        __PRETTY_FUNCTION__, peer_address.ToString().c_str());
    return nullptr;
  }

  LOG_INFO(LOG_TAG,
           "%s: Create peer: peer_address=%s peer_id=%d",
           __PRETTY_FUNCTION__, peer_address.ToString().c_str(), peer_id);
  //get the set id from CSIP.
  //TODO: need UUID ?
  Uuid uuid = Uuid::kEmpty;
  LOG_INFO(LOG_TAG, "%s CAP UUID = %s", __func__,
           uuid.ToString().c_str());
  set_id = BTA_CsipGetDeviceSetId(peer_address, uuid);
  BTIF_TRACE_EVENT("%s: set id : %d", __func__, set_id);
  peer = new BtifCapPeer(peer_address, CAP_TSEP_SNK, peer_id, set_id); //avdt_sep_snk to be corrected
  peers_.insert(std::make_pair(peer_address, peer));
//  set_peers_.insert(std::make_pair(set_id, peer));
  peer->Init();
  return peer;
}

bool BtifCapInitiator::AllowedToConnect(const RawAddress& peer_address) const {
  int connected = 0;

  // Count peers that are in the process of connecting or already connected
  for (auto it : peers_) {
    const BtifCapPeer* peer = it.second;
    switch (peer->StateMachine().StateId()) {
      case BtifCapStateMachine::kStateOpening:
      case BtifCapStateMachine::kStateOpened:
      case BtifCapStateMachine::kStateStarted:
      case BtifCapStateMachine::kStateReconfiguring:
        if (peer->PeerAddress() == peer_address) {
          return true;  // Already connected or accounted for
        }
        connected++;
        break;
      default:
        break;
    }
  }
  return (connected < max_connected_peers_);
}

bool BtifCapInitiator::IsCapIdle() const {
  int connected = 0;

  // Count peers that are in the process of connecting or already connected
  for (auto it : peers_) {
    const BtifCapPeer* peer = it.second;
    switch (peer->StateMachine().StateId()) {
      case BtifCapStateMachine::kStateOpening:
      case BtifCapStateMachine::kStateOpened:
      case BtifCapStateMachine::kStateStarted:
      case BtifCapStateMachine::kStateReconfiguring:
      case BtifCapStateMachine::kStateClosing:
        connected++;
        break;
      default:
        break;
    }
  }
  return (connected == 0);
}

bool BtifCapInitiator::IsSetIdle(uint8_t setId) const {
  int connected = 0;
  tBTA_CSIP_CSET cset_info = BTA_CsipGetCoordinatedSet(setId);
  std::vector<RawAddress>::iterator itr;
  if ((cset_info.set_members).size() > 0) {
    for (itr = (cset_info.set_members).begin(); itr != (cset_info.set_members).end(); itr++) {
      BtifCapPeer* peer = btif_cap_initiator.FindPeer(*itr);
      switch (peer->StateMachine().StateId()) {
        case BtifCapStateMachine::kStateOpening:
        case BtifCapStateMachine::kStateOpened:
        case BtifCapStateMachine::kStateStarted:
        case BtifCapStateMachine::kStateReconfiguring:
        case BtifCapStateMachine::kStateClosing:
          connected++;
          break;
        default:
          break;
      }
    }
  }
  return (connected == 0);
}

bool BtifCapInitiator::IsOtherSetPeersIdle(const RawAddress& peer_address, uint8_t setId) const {
  int connected = 0;
  tBTA_CSIP_CSET cset_info = BTA_CsipGetCoordinatedSet(setId);
  std::vector<RawAddress>::iterator itr;
  if ((cset_info.set_members).size() > 0) {
    for (itr = (cset_info.set_members).begin(); itr != (cset_info.set_members).end(); itr++) {
      if (*itr  == peer_address) continue;
      BtifCapPeer* peer = btif_cap_initiator.FindPeer(*itr);
      if (peer == nullptr) continue;
      switch (peer->StateMachine().StateId()) {
        case BtifCapStateMachine::kStateOpening:
        case BtifCapStateMachine::kStateOpened:
        case BtifCapStateMachine::kStateStarted:
        case BtifCapStateMachine::kStateReconfiguring:
        case BtifCapStateMachine::kStateClosing:
          connected++;
          break;
        default:
          break;
      }
    }
  }
  return (connected == 0);
}

bool BtifCapInitiator::DeletePeer(const RawAddress& peer_address) {
  auto it = peers_.find(peer_address);
  if (it == peers_.end()) return false;
  BtifCapPeer* peer = it->second;
  peer->Cleanup();
  peers_.erase(it);
  delete peer;
  auto itr  = cig_id_.find(peer_address);
  if (itr == cig_id_.end()) return false;
  cig_id_.erase(itr);
  return true;
}

void BtifCapInitiator::DeleteIdlePeers() {
  for (auto it = peers_.begin(); it != peers_.end();) {
    BtifCapPeer* peer = it->second;
    auto prev_it = it++;
    if (!peer->CanBeDeleted()) continue;
    LOG_INFO(LOG_TAG, "%s: Deleting idle peer: %s ", __func__,
             peer->PeerAddress().ToString().c_str());
    peer->Cleanup();
    peers_.erase(prev_it);
    delete peer;
  }
  for (auto itr  = cig_id_.begin(); itr != cig_id_.end(); itr++) {
    cig_id_.erase(itr);
  }
}

void BtifCapInitiator::CleanupAllPeers() {
  while (!peers_.empty()) {
    auto it = peers_.begin();
    BtifCapPeer* peer = it->second;
    peer->Cleanup();
    peers_.erase(it);
    delete peer;
  }
  while (!cig_id_.empty()) {
    auto itr = cig_id_.begin();
    cig_id_.erase(itr);
  }
//  set_peers_.clear();
}

class UcastClientCallbacksImpl : public UcastClientCallbacks {
 public:
  ~UcastClientCallbacksImpl() = default;
  void OnStreamState(const RawAddress& address,
                              std::vector<StreamStateInfo> streams_state_info) override {
    LOG(INFO) << __func__;
    BtifCapPeer* peer = btif_cap_initiator.FindPeer(address);
    if (peer == nullptr) {
      BTIF_TRACE_DEBUG("%s: Peer is NULL", __PRETTY_FUNCTION__);
    }
    for (auto it = streams_state_info.begin(); it != streams_state_info.end(); ++it) {
      LOG(WARNING) << __func__ << " address " << address;
      LOG(WARNING) << __func__ << " stream type " << (it->stream_type.type);
      LOG(WARNING) << __func__ << " stream dir " << loghex(it->stream_type.direction);
      LOG(WARNING) << __func__ << " stream state " << static_cast<int> (it->stream_state);
      switch (it->stream_state) {
        case StreamState::DISCONNECTED:
        case StreamState::DISCONNECTING: {
          tBTA_CAP_STATE_INFO data = {.bd_addr = address, .stream_type = it->stream_type,
                                      .stream_state = it->stream_state, .reason = it->reason};
          btif_cap_handle_evt(BTA_CAP_DISCONNECT_EVT, (char*)&data);
        } break;

        case StreamState::CONNECTING:
        case StreamState::CONNECTED: {
          tBTA_CAP_STATE_INFO data = {.bd_addr = address, .stream_type = it->stream_type,
                                      .stream_state = it->stream_state, .reason = it->reason};
          btif_cap_handle_evt(BTA_CAP_CONNECT_EVT, (char*)&data);
        } break;

        case StreamState::STARTING:
        case StreamState::STREAMING: {
          tBTA_CAP_STATE_INFO data = {.bd_addr = address, .stream_type = it->stream_type,
                                      .stream_state = it->stream_state, .reason = it->reason};
          btif_cap_handle_evt(BTA_CAP_START_EVT, (char*)&data);
        } break;

        case StreamState::STOPPING: {
          tBTA_CAP_STATE_INFO data = {.bd_addr = address, .stream_type = it->stream_type,
                                      .stream_state = it->stream_state, .reason = it->reason};
          btif_cap_handle_evt(BTA_CAP_STOP_EVT, (char*)&data);
        } break;

        case StreamState::RECONFIGURING: {
          tBTA_CAP_STATE_INFO data = {.bd_addr = address, .stream_type = it->stream_type,
                                      .stream_state = it->stream_state, .reason = it->reason};
          btif_cap_handle_evt(BTA_CAP_RECONFIG_EVT, (char*)&data);
        } break;
      } break;
    }
  }
  void OnStreamConfig(const RawAddress& address,
                      std::vector<StreamConfigInfo> streams_config_info) override {
    LOG(INFO) << __func__;
    BtifCapPeer* peer = btif_cap_initiator.FindPeer(address);
    if (peer == nullptr) {
      BTIF_TRACE_DEBUG("%s: Peer is NULL", __PRETTY_FUNCTION__);
    }
    for (auto it = streams_config_info.begin(); it != streams_config_info.end(); ++it) {
      tBTA_CAP_CONFIG_INFO data = {.bd_addr = address, .stream_type = it->stream_type,
                                   .codec_config = it->codec_config, .audio_location = it->audio_location,
                                   .qos_config = it->qos_config, .codecs_selectable = it->codecs_selectable};
      btif_cap_handle_evt(BTA_CAP_CONFIG_EVT, (char*)&data);
    }
  }

  void OnStreamAvailable(const RawAddress& bd_addr, uint16_t src_audio_contexts,
                                      uint16_t sink_audio_contexts) override {
     LOG(INFO) << __func__;
     //Need to use during START of src and sink audio context
     BTIF_TRACE_DEBUG("%s: Peer %s, src_audio_context: 0x%x, sink_audio_contexts: 0x%x",
                      __func__,
                      bd_addr.ToString().c_str(), src_audio_contexts, sink_audio_contexts);
  }
};

static UcastClientCallbacksImpl sUcastClientCallbacks;

bt_status_t BtifCapInitiator::Init(
    btcap_initiator_callbacks_t* callbacks, int max_connected_acceptors,
    const std::vector<CodecConfig>& codec_priorities) {
  LOG_INFO(LOG_TAG, "%s: max_connected_acceptors=%d", __PRETTY_FUNCTION__,
           max_connected_acceptors);
  if (enabled_) return BT_STATUS_SUCCESS;
  CleanupAllPeers();
  max_connected_peers_ = max_connected_acceptors;
  alarm_free(music_set_lock_release_timer_);
  alarm_free(voice_set_lock_release_timer_);
  alarm_free(cap_group_procedure_timer_);
  music_set_lock_release_timer_ = alarm_new("btif_cap_initiator.music_set_lock_release_timer");
  voice_set_lock_release_timer_ = alarm_new("btif_cap_initiator.voice_set_lock_release_timer");
  cap_group_procedure_timer_ = alarm_new("btif_cap_initiator.cap_group_procedure_timer");

  callbacks_ = callbacks;
  //init local capabilties
  init_local_capabilities();

  // register CAP with AHIM
  btif_register_cb();

  btif_tmap_init();
  bt_status_t status1 = btif_cap_initiator_execute_service(true);
  if (status1 == BT_STATUS_SUCCESS) {
    BTIF_TRACE_EVENT("%s: status success", __func__);
  }
  if (sUcastClientInterface != nullptr) {
    LOG_INFO(LOG_TAG, "%s Cleaning up BAP client Interface before initializing...",
             __PRETTY_FUNCTION__);
    sUcastClientInterface->Cleanup();
    sUcastClientInterface = nullptr;
  }
  sUcastClientInterface = bluetooth::bap::ucast::btif_bap_uclient_get_interface();


  if (sUcastClientInterface == nullptr) {
    LOG_ERROR(LOG_TAG, "%s Failed to get BAP Interface", __PRETTY_FUNCTION__);
    return BT_STATUS_FAIL;
  }
  sUcastClientInterface->Init(&sUcastClientCallbacks);
  enabled_ = true;
  return BT_STATUS_SUCCESS;
}

void BtifCapStateMachine::StateIdle::OnEnter() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());

  peer_.ClearAllFlags();

  // Delete peers that are re-entering the Idle state
  if (peer_.IsAcceptor()) {
    do_in_bta_thread(FROM_HERE, base::Bind(&BtifCapInitiator::DeleteIdlePeers,
                                            base::Unretained(&btif_cap_initiator)));
  }
}

void BtifCapStateMachine::StateIdle::OnExit() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());
}

bool BtifCapStateMachine::StateIdle::ProcessEvent(uint32_t event, void* p_data) {
  BTIF_TRACE_DEBUG("%s: Peer %s : event=%s flags=%s music_active_peer=%s voice_active_peer=%s",
                   __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
                   BtifCapEvent::EventName(event).c_str(),
                   peer_.FlagsToString().c_str(),
                   logbool(peer_.IsPeerActiveForMusic()).c_str(),
                   logbool(peer_.IsPeerActiveForVoice()).c_str());

  switch (event) {
    case BTIF_CAP_STOP_STREAM_REQ_EVT:
    case BTIF_CAP_SUSPEND_STREAM_REQ_EVT:
      break;

    case BTIF_CAP_DISCONNECT_REQ_EVT: {// may not be needed
        StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                             .audio_context = CONTENT_TYPE_MEDIA,
                             .direction = ASE_DIRECTION_SINK
                            };
        std::vector<StreamType> disconnect_streams;
        disconnect_streams.push_back(type_1);
        if (!sUcastClientInterface) break;
          sUcastClientInterface->Disconnect(peer_.PeerAddress(), disconnect_streams);

      // Re-enter Idle so the peer can be deleted
      peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);
    }
    break;

    case BTIF_CAP_CONNECT_REQ_EVT: {
      tBTIF_CAP_CONN_DISC* p_bta_data = (tBTIF_CAP_CONN_DISC*)p_data;
      bool can_connect = true;
      peer_.SetOutgoingConnection(event == BTIF_CAP_CONNECT_REQ_EVT);
      // Check whether connection is allowed
      if (peer_.IsAcceptor()) {
        //There is no char in current spec. Should we check TMAP role here?
        // shall we assume TMAP role would have been checked in apps and no need to check here?
        can_connect = btif_cap_initiator.AllowedToConnect(peer_.PeerAddress());
        if (!can_connect) disconnect_cap_initiator(peer_.PeerAddress(), p_bta_data->contextType);
      }
      if (!can_connect) {
        BTIF_TRACE_ERROR(
            "%s: Cannot connect to peer %s: too many connected "
            "peers",
            __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str());
        break;
      }
      if (SelectCodecConfig(peer_.PeerAddress(), false))
        BTIF_TRACE_DEBUG("%s: codec config is set", __PRETTY_FUNCTION__);
      StreamConnect conn_info;
      CodecQosConfig conf;
      conn_info.stream_type.type = CONTENT_TYPE_MEDIA; // media
      conn_info.stream_type.audio_context = CONTENT_TYPE_MEDIA;
      conf = peer_.get_peer_media_codec_qos_config();
      print_codec_parameters(conf.codec_config);
      print_qos_parameters(conf.qos_config);
      conn_info.stream_type.direction = ASE_DIRECTION_SINK;
      conn_info.codec_qos_config_pair.push_back(conf);
      std::vector<StreamConnect> streams;
      streams.push_back(conn_info);
      if (false) {//enable when GMAP support is available
        StreamConnect conn_voice;
        CodecQosConfig config;
        conn_voice.stream_type.type = CONTENT_TYPE_CONVERSATIONAL; // media
        config = peer_.get_peer_voice_codec_qos_config();
        print_codec_parameters(config.codec_config);
        print_qos_parameters(config.qos_config);
        conn_voice.stream_type.direction = ASE_DIRECTION_SRC;
        conn_voice.codec_qos_config_pair.push_back(config);
        streams.push_back(conn_voice);
      }
      if (!sUcastClientInterface) break;//need to check is_direct should be bool/bitmask ?
        sUcastClientInterface->Connect(peer_.PeerAddress(), true, streams);
      peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateOpening);
    } break;

    default:
      BTIF_TRACE_WARNING("%s: Peer %s : Unhandled event=%s",
                         __PRETTY_FUNCTION__,
                         peer_.PeerAddress().ToString().c_str(),
                         BtifCapEvent::EventName(event).c_str());
      return false;
  }

  return true;
}

void BtifCapStateMachine::StateOpening::OnEnter() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());

}

void BtifCapStateMachine::StateOpening::OnExit() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());
}

bool BtifCapStateMachine::StateOpening::ProcessEvent(uint32_t event,
                                                    void* p_data) {
  BTIF_TRACE_DEBUG("%s: Peer %s : event=%s flags=%s music_active_peer=%s voice_active_peer=%s",
                   __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
                   BtifCapEvent::EventName(event).c_str(),
                   peer_.FlagsToString().c_str(),
                   logbool(peer_.IsPeerActiveForMusic()).c_str(),
                   logbool(peer_.IsPeerActiveForVoice()).c_str());

  switch (event) {
    case BTIF_CAP_STOP_STREAM_REQ_EVT:
    case BTIF_CAP_SUSPEND_STREAM_REQ_EVT:
      break;  // Ignore

    case BTA_CAP_CONNECT_EVT: {
      tBTIF_CAP* p_bta_data = (tBTIF_CAP*)p_data;
      btcap_connection_state_t state;
      uint8_t status = (uint8_t)p_bta_data->state_info.stream_state;
      uint16_t contextType = p_bta_data->state_info.stream_type.type;

      LOG_INFO(
          LOG_TAG, "%s: Peer %s : event=%s flags=%s status=%d contextType=%d",
          __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
          BtifCapEvent::EventName(event).c_str(), peer_.FlagsToString().c_str(),
          status, contextType);
      if (contextType == CONTENT_TYPE_MEDIA) {
        if (p_bta_data->state_info.stream_state == StreamState::CONNECTED) {
          state = BTCAP_CONNECTION_STATE_CONNECTED;
          // Report the connection state to the application
          btif_report_connection_state(peer_.PeerAddress(), state, CONTEXT_TYPE_MUSIC);
          // Change state to OPENED
          BTIF_TRACE_DEBUG("%s: received connected state from BAP for media, move in opened state", __func__);
          peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateOpened);
        } else if (p_bta_data->state_info.stream_state == StreamState::CONNECTING) {
          BTIF_TRACE_DEBUG("%s: received connecting state from BAP, ignore", __func__);
          //ignore
        }
      } else if (contextType == CONTENT_TYPE_CONVERSATIONAL) {
        if (p_bta_data->state_info.stream_state == StreamState::CONNECTED) {
        state = BTCAP_CONNECTION_STATE_CONNECTED;
        // Report the connection state to the application
        btif_report_connection_state(peer_.PeerAddress(), state, CONTEXT_TYPE_MUSIC);
        // Change state to OPENED
        BTIF_TRACE_DEBUG("%s: received connected state from BAP for voice, move in opened state", __func__);
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateOpened);
        } else if (p_bta_data->state_info.stream_state == StreamState::CONNECTING) {
          BTIF_TRACE_DEBUG("%s: received connecting state from BAP, ignore", __func__);
          //ignore
        }
      }
    } break;

    case BTA_CAP_DISCONNECT_EVT:{
      tBTIF_CAP* p_bta_data = (tBTIF_CAP*)p_data;
      //tBTIF_CAP_STATUS status = (uint8_t)p_bta_data->state_info.stream_state;
      uint16_t contextType = p_bta_data->state_info.stream_type.type;
      if (p_bta_data->state_info.stream_state == StreamState::DISCONNECTED) {
        btif_report_connection_state(peer_.PeerAddress(),
                                     BTCAP_CONNECTION_STATE_DISCONNECTED, CONTEXT_TYPE_MUSIC);
      } else {
        // do we need to update Disconnected when disconnecting evt is coming from BAP
        break;
      }
      if (contextType == CONTENT_TYPE_MEDIA) {
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);
      } else {
        /* remain in opening state due to other opening contexttype*/
      }
    }
    break;

    case BTIF_CAP_DISCONNECT_REQ_EVT:{
      StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                           .audio_context = CONTENT_TYPE_MEDIA,
                           .direction = ASE_DIRECTION_SINK
                          };
      std::vector<StreamType> disconnect_streams;
      disconnect_streams.push_back(type_1);
      if (!sUcastClientInterface) break;
        sUcastClientInterface->Disconnect(peer_.PeerAddress(), disconnect_streams);
      btif_report_connection_state(peer_.PeerAddress(),
                                   BTCAP_CONNECTION_STATE_DISCONNECTED, peer_.GetContextType());

      peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);
    }
    break;

    case BTIF_CAP_CONNECT_REQ_EVT: {
      // The device has moved already to Opening, hence don't report the
      // connection state.
      BTIF_TRACE_WARNING(
          "%s: Peer %s : event=%s : device is already connecting, "
          "ignore Connect request",
          __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
          BtifCapEvent::EventName(event).c_str());
    } break;

    case BTA_CAP_CONFIG_EVT: {//Now handled in reconfiguring state - need to check though
       tBTIF_CAP* p_cap_data = (tBTIF_CAP*)p_data;
       uint16_t contextType = p_cap_data->state_info.stream_type.type;
       if (contextType == CONTENT_TYPE_MEDIA) {
         current_media_config = p_cap_data->config_info.codec_config;
         if (mandatory_codec_selected) {
           BTIF_TRACE_DEBUG("%s: Mandatory codec selected, do not store config", __PRETTY_FUNCTION__);
         } else {
           BTIF_TRACE_DEBUG("%s: store configuration", __PRETTY_FUNCTION__);
         }
         CodecConfig callback_config = {CodecIndex::CODEC_INDEX_SOURCE_LC3,
                                        CodecPriority::CODEC_PRIORITY_DEFAULT,
                                        CodecSampleRate::CODEC_SAMPLE_RATE_48000,
                                        CodecBPS::CODEC_BITS_PER_SAMPLE_24,
                                        CodecChannelMode::CODEC_CHANNEL_MODE_STEREO, 0, 0, 0, 0};
         btif_cap_report_source_codec_state(peer_.PeerAddress(), callback_config,
                                            unicast_codecs_capabilities,
                                            unicast_codecs_capabilities, CONTEXT_TYPE_MUSIC);
       } else if (contextType == CONTENT_TYPE_CONVERSATIONAL) {
         current_voice_config = p_cap_data->config_info.codec_config;
       }
      //Handle BAP START if reconfig comes in mid of streaming
      //peer_.SetStreamReconfigInfo(p_cap->cap_reconfig);
      //TODO: local capabilities
      //CodecConfig record = p_bta_data->cap_reconfig.codec_config;
      //saving codec config as negotiated parameter as true
      //btif_pacs_add_record(peer_.PeerAddress(), true, CodecDirection::CODEC_DIR_SRC, &record);

    } break;

    default:
      BTIF_TRACE_WARNING("%s: Peer %s : Unhandled event=%s",
                         __PRETTY_FUNCTION__,
                         peer_.PeerAddress().ToString().c_str(),
                         BtifCapEvent::EventName(event).c_str());
      return false;
  }
  return true;
}

bool btif_peer_device_is_streaming(int Id) {
    BTIF_TRACE_DEBUG("%s", __func__);
    bool is_streaming = false;
    tBTA_CSIP_CSET cset_info; // need to do memset ?
    memset(&cset_info, 0, sizeof(tBTA_CSIP_CSET));
    cset_info = BTA_CsipGetCoordinatedSet(Id);
    if (cset_info.size == 0) {
      BTIF_TRACE_ERROR("%s: CSET info size is zero, return", __func__);
      return false;
    }
    std::vector<RawAddress>::iterator itr;
    BTIF_TRACE_DEBUG("%s: size of set members %d", __func__, (cset_info.set_members).size());
    if ((cset_info.set_members).size() > 0) {
      for (itr =(cset_info.set_members).begin(); itr != (cset_info.set_members).end(); itr++) {
        BtifCapPeer* peer = btif_cap_initiator.FindPeer(*itr);
        if (peer != nullptr && peer->IsStreaming() &&
            !peer->CheckFlags(BtifCapPeer::kFlagPendingLocalSuspend)) {
          BTIF_TRACE_DEBUG("%s: peer is streaming %s ", __func__, peer->PeerAddress().ToString().c_str());
          is_streaming = true;
          break;
        }
      }
    }
    return is_streaming;
}

void BtifCapStateMachine::StateOpened::OnEnter() {
  BTIF_TRACE_DEBUG("%s: Peer %s, Peer SetId = %d, MusicActiveSetId = %d", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str(), peer_.SetId(),
                   btif_cap_initiator.MusicActiveCSetId());
  if (peer_.GetContextType() == CONTEXT_TYPE_MUSIC) {
    peer_.ClearFlags(BtifCapPeer::kFlagPendingLocalSuspend |
                     BtifCapPeer::kFlagPendingStart |
                     BtifCapPeer::kFlagPendingStop);
  }
  //Start the lock release timer here.
  //check if peer device is in started state
  if (btif_peer_device_is_streaming(peer_.SetId())) {
      StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                           .audio_context = CONTENT_TYPE_MEDIA,
                           .direction = ASE_DIRECTION_SINK
                          };
      std::vector<StreamType> start_streams;
      start_streams.push_back(type_1);
      sUcastClientInterface->Start(peer_.PeerAddress(), start_streams);
      peer_.SetFlags(BtifCapPeer::kFlagPendingStart);
  }

  if (peer_.StateMachine().PreviousStateId() == BtifCapStateMachine::kStateStarted) {
    BTIF_TRACE_DEBUG("%s: Entering Opened from Started State", __PRETTY_FUNCTION__);
    if ((btif_cap_initiator.GetGroupLockStatus(peer_.SetId()) !=
         BtifCapInitiator::kFlagStatusUnknown) &&
         alarm_is_scheduled(btif_cap_initiator.CapGroupProcedureTimer())) {
      BTIF_TRACE_DEBUG("%s: All locked and stop/suspend requested device have stopped, ack mm audio", __func__);
      btif_cap_check_and_cancel_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
      tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
      if (pending_cmd == A2DP_CTRL_CMD_STOP ||
         pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
        btif_cap_source_on_suspended(A2DP_CTRL_ACK_SUCCESS);
      } else if (pending_cmd == A2DP_CTRL_CMD_START) {
        btif_cap_on_started(A2DP_CTRL_ACK_SUCCESS);
      } else {
        BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
      }
      btif_cap_check_and_start_lock_release_timer(btif_cap_initiator.MusicActiveCSetId());
    }
  }

  if (peer_.StateMachine().PreviousStateId() == BtifCapStateMachine::kStateStarted) {
    BTIF_TRACE_DEBUG("%s: Entering Opened from Started State", __PRETTY_FUNCTION__);
    if ((btif_cap_initiator.MusicActiveCSetId() > 0) &&
        (btif_cap_initiator.GetGroupLockStatus(btif_cap_initiator.MusicActiveCSetId()) == BtifCapInitiator::kFlagStatusLocked)) {
      BTIF_TRACE_DEBUG("%s: ", __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str());
      btif_cap_check_and_start_lock_release_timer(btif_cap_initiator.MusicActiveCSetId());
    }
  }
}

void BtifCapStateMachine::StateOpened::OnExit() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());

  peer_.ClearFlags(BtifCapPeer::kFlagPendingStart);
}

bool BtifCapStateMachine::StateOpened::ProcessEvent(uint32_t event,
                                                   void* p_data) {
  tBTIF_CAP* p_cap = (tBTIF_CAP*)p_data;

  BTIF_TRACE_DEBUG("%s: Peer %s : event=%s flags=%s music_active_peer=%s voice_active_peer=%s",
                   __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
                   BtifCapEvent::EventName(event).c_str(),
                   peer_.FlagsToString().c_str(),
                   logbool(peer_.IsPeerActiveForMusic()).c_str(),
                   logbool(peer_.IsPeerActiveForVoice()).c_str());

  switch (event) {
    case BTIF_CAP_STOP_STREAM_REQ_EVT:
    case BTIF_CAP_SUSPEND_STREAM_REQ_EVT:
      break;  // Ignore

    case BTIF_CAP_START_STREAM_REQ_EVT: {
      //Can be either music or voice, prior to coming here,
      //this must have been evaluated for locking logic + grp logic
      StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                           .audio_context = CONTENT_TYPE_MEDIA,
                           .direction = ASE_DIRECTION_SINK
                          };
      std::vector<StreamType> start_streams;
      start_streams.push_back(type_1);
      LOG_INFO(LOG_TAG, "%s: Peer %s : event=%s flags=%s", __PRETTY_FUNCTION__,
               peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),
               peer_.FlagsToString().c_str());
      if (!sUcastClientInterface) break;
        sUcastClientInterface->Start(peer_.PeerAddress(), start_streams);
        peer_.SetFlags(BtifCapPeer::kFlagPendingStart);
    }
    break;

    case BTA_CAP_START_EVT: {
      tBTIF_CAP_STATUS status = (uint8_t)p_cap->state_info.stream_state;
      //int contextType = p_cap->state_info.stream_type.type;
      LOG_INFO(LOG_TAG,
               "%s: Peer %s : event=%s status=%d ",
               __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),status);

      if (p_cap->state_info.stream_state == StreamState::STARTING) {
        //Check what to do in this case
        BTIF_TRACE_DEBUG("%s: BAP returned as starting, ignore", __PRETTY_FUNCTION__);
        break;
      } else if (p_cap->state_info.stream_state == StreamState::STREAMING){
        peer_.ClearFlags(BtifCapPeer::kFlagPendingStart);
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateStarted);
      }
    } break;

    case BTIF_CAP_DISCONNECT_REQ_EVT:{
      StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                           .audio_context = CONTENT_TYPE_MEDIA,
                           .direction = ASE_DIRECTION_SINK
                          };
      std::vector<StreamType> disconnect_streams;
      disconnect_streams.push_back(type_1);
      if (!sUcastClientInterface) break;
        sUcastClientInterface->Disconnect(peer_.PeerAddress(), disconnect_streams);
      // Inform the application that we are disconnecting
      btif_report_connection_state(peer_.PeerAddress(),
                                   BTCAP_CONNECTION_STATE_DISCONNECTING, CONTEXT_TYPE_MUSIC);
      // Wait in closing state until fully closed
      peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateClosing);

    }
    break;

    case BTA_CAP_STOP_EVT: {
      int contextType = p_cap->cap_connect.streams_info.stream_type.type;
      btif_report_audio_state(peer_.PeerAddress(), BTCAP_AUDIO_STATE_STOPPED, CONTEXT_TYPE_MUSIC);
      if (contextType == CONTENT_TYPE_MEDIA)
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);

    }
    break;

    case BTA_CAP_CONFIG_EVT: //Now handled in reconfiguring state - need to check though
      //Update codec config and qos config to TMAP and store it
      //Handle BAP START if reconfig comes in mid of streaming
      //peer_.SetStreamReconfigInfo(p_cap->cap_reconfig);
      //TODO: local capabilities
      //btif_cap_report_source_codec_state(peer_.PeerAddress(), p_cap->cap_reconfig.codec_config,
        //                                 peer_.local_capabilities,
          //                               p_cap->cap_reconfig.codecs_selectable);
      //CodecConfig record = p_bta_data->cap_reconfig.codec_config;
      //saving codec config as negotiated parameter as true
      //btif_pacs_add_record(peer_.PeerAddress(), true, CodecDirection::CODEC_DIR_SRC, &record);

      break;

    case BTA_CAP_RECONFIG_EVT://TODO: need to check if update to app

    case BTIF_CAP_CONNECT_REQ_EVT: ///CAn this event come in OPENED state ?
      /*bool can_connect = true;
      peer_.SetOutgoingConnection(event == BTIF_CAP_CONNECT_REQ_EVT);
      // Check whether connection is allowed
      if (peer_.IsAcceptor()) {
        //TODO: Sumit Need to check if peer is Acceptor ?
        There is no char in current spec. Should we check TMAP role here?
        // shall we assume TMAP role would have been checked in apps and no need to check here?
        can_connect = btif_cap_initiator.AllowedToConnect(peer_.PeerAddress());
        if (!can_connect) disconnect_cap_initiator(peer_.PeerAddress());
      }
      if (!can_connect) {
        BTIF_TRACE_ERROR(
            "%s: Cannot connect to peer %s: too many connected "
            "peers",
            __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str());
        if (peer_.OutgoingConnection()) {
          //btif_queue_advance(); //Sumit: No need to advance queue. queue impli doesn't exist.
        }
        break;
      }
      if (!sUcastClientInterface) break;
        sUcastClientInterface->Start(peer_.PeerAddress(), ASE_DIRECTION_SOURCE, peer_.GetStreamBasicInfo()); //Sumit: This is BAPOpen request from here needs contextType
      //peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateOpening); //Remain in Opened
    } */
    break;

    case BTA_CAP_CONNECT_EVT: {// above evnt can come and handle for voice/media case
      tBTIF_CAP_STATUS status = (uint8_t)p_cap->state_info.stream_state;
      int contextType = p_cap->state_info.stream_type.type;

      LOG_INFO(
          LOG_TAG, "%s: Peer %s : event=%s status=%d",
          __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
          BtifCapEvent::EventName(event).c_str(),status);
      if (peer_.CheckFlags(BtifCapPeer::kFlagPendingLocalSuspend)) {
        peer_.ClearFlags(BtifCapPeer::kFlagPendingLocalSuspend);
        BTIF_TRACE_DEBUG("%s: peer device is suspended, send MM any pending ACK", __func__);
        tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
        if (pending_cmd == A2DP_CTRL_CMD_STOP ||
         pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
         btif_cap_source_on_suspended(A2DP_CTRL_ACK_SUCCESS);
        } else if (pending_cmd == A2DP_CTRL_CMD_START) {
          btif_cap_on_started(A2DP_CTRL_ACK_SUCCESS);
        } else {
         BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
        }
        break;
      }
      if (p_cap->state_info.stream_state == StreamState::CONNECTED) {
        //btcap_connection_state_t state = BTCAP_CONNECTION_STATE_CONNECTED;
        if (contextType == CONTENT_TYPE_MEDIA) {
            if (peer_.IsPeerActiveForMusic()) {
              LOG(INFO) << __PRETTY_FUNCTION__ << " : Peer " << peer_.PeerAddress()
                    << " : Reconfig done - calling startSession() to audio HAL";
              std::promise<void> peer_ready_promise;
              std::future<void> peer_ready_future = peer_ready_promise.get_future();
              //TODO: cannot use peer addr here, must need group address.
              btif_cap_source_start_session(peer_.PeerAddress());
              //Perform group operation here
            }
            if (peer_.CheckFlags(BtifCapPeer::kFlagPendingStart)) {
              LOG(INFO) << __PRETTY_FUNCTION__ << " : Peer " << peer_.PeerAddress()
                        << " : Reconfig done - calling BTA_AvStart()";
              StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                                   .audio_context = CONTENT_TYPE_MEDIA,
                                   .direction = ASE_DIRECTION_SINK
                                  };
              std::vector<StreamType> start_streams;
              start_streams.push_back(type_1);
              if (!sUcastClientInterface) break;
                sUcastClientInterface->Start(peer_.PeerAddress(), start_streams);
            }
        } else if (contextType == CONTENT_TYPE_CONVERSATIONAL) {
            BTIF_TRACE_DEBUG("%s: voice context connected, remain in opened state", __func__);
            //btif_report_connection_state(peer_.PeerAddress(),
            //                       BTCAP_CONNECTION_STATE_CONNECTED, CONTEXT_TYPE_VOICE);
        }
      } else {
        //Nedd to check for connecting case
      }
    } break;

    case BTA_CAP_DISCONNECT_EVT: {
      //tBTIF_CAP_STATUS status = (uint8_t)p_cap->state_info.stream_state;
      int context_type = p_cap->state_info.stream_type.type;
      if (p_cap->state_info.stream_state == StreamState::DISCONNECTED) {
        btif_report_connection_state(peer_.PeerAddress(),
                                     BTCAP_CONNECTION_STATE_DISCONNECTED, CONTEXT_TYPE_MUSIC);
      } else if (p_cap->state_info.stream_state == StreamState::DISCONNECTING) {
        BTIF_TRACE_DEBUG("%s: remote initiated disconnection, update disconnecting", __func__);
        btif_report_connection_state(peer_.PeerAddress(),
                                     BTCAP_CONNECTION_STATE_DISCONNECTING, CONTEXT_TYPE_MUSIC);
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateClosing);
        break;
      }
      if (context_type == CONTENT_TYPE_MEDIA) {
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);
      } else {
        /* remain in opening state due to other opening contexttype*/
      }
    }
    break;

    case BTIF_CAP_RECONFIG_REQ_EVT: {
        isReconfiguring = true;
        std::vector<StreamReconfig> reconf_streams;
        StreamReconfig reconf_info;
        reconf_info.stream_type.type = p_cap->cap_reconfig.streams_info.stream_type.type;
        // TODO to change audio context based on use case ( media or gaming )
        reconf_info.stream_type.audio_context =
                         p_cap->cap_reconfig.streams_info.stream_type.type;
        reconf_info.reconf_type = p_cap->cap_reconfig.streams_info.reconf_type;
        reconf_info.stream_type.direction = p_cap->cap_reconfig.streams_info.stream_type.direction;
        reconf_info.codec_qos_config_pair = p_cap->cap_reconfig.streams_info.codec_qos_config_pair;
        reconf_streams.push_back(reconf_info);
        if (!sUcastClientInterface) break;
          sUcastClientInterface->Reconfigure(peer_.PeerAddress(), reconf_streams);
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateReconfiguring);
    }
    break;
    default:
      BTIF_TRACE_WARNING("%s: Peer %s : Unhandled event=%s",
                         __PRETTY_FUNCTION__,
                         peer_.PeerAddress().ToString().c_str(),
                         BtifCapEvent::EventName(event).c_str());
      return false;
  }
  return true;
}

bool btif_cap_check_if_requested_devices_started() {
  std::vector<RawAddress>::iterator itr;
  if ((btif_cap_initiator.locked_devices).size() > 0) {
    for (itr = (btif_cap_initiator.locked_devices).begin(); itr != (btif_cap_initiator.locked_devices).end(); itr++) {
      BTIF_TRACE_DEBUG("%s: address =%s", __func__, *itr->ToString().c_str());
      BtifCapPeer* peer = btif_cap_initiator.FindPeer(*itr);
      if ((peer == nullptr) || (peer != nullptr && !peer->IsStreaming())) {
        break;
      }
    }
    if (itr == (btif_cap_initiator.locked_devices).end()) {
      return true;
    }
  }
  return false;
}

bool btif_cap_check_if_requested_devices_stopped() {
  std::vector<RawAddress>::iterator itr;
  if ((btif_cap_initiator.locked_devices).size() > 0) {
    for (itr = (btif_cap_initiator.locked_devices).begin(); itr != (btif_cap_initiator.locked_devices).end(); itr++) {
      BTIF_TRACE_DEBUG("%s: address =%s", __func__, *itr->ToString().c_str());
      BtifCapPeer* peer = btif_cap_initiator.FindPeer(*itr);
      if ((peer == nullptr) || (peer != nullptr /*&& !peer->IsSuspended()*/)) {
        break;
      }
    }
    if (itr == (btif_cap_initiator.locked_devices).end()) {
      return true;
    }
  }
  return false;
}

void BtifCapStateMachine::StateStarted::OnEnter() {
  BTIF_TRACE_DEBUG("%s: Peer %s, Peer SetId = %d, MusicActiveSetId = %d", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str(),
                   peer_.SetId(), btif_cap_initiator.MusicActiveCSetId());

  // We are again in started state, clear any remote suspend flags
  if (peer_.GetContextType() == CONTEXT_TYPE_MUSIC)
    peer_.ClearFlags(BtifCapPeer::kFlagRemoteSuspend);

  // Report that we have entered the Streaming stage. Usually, this should
  // be followed by focus grant. See update_audio_focus_state()
  btif_report_audio_state(peer_.PeerAddress(), BTCAP_AUDIO_STATE_STARTED, peer_.GetContextType());
  if (alarm_is_scheduled(btif_cap_initiator.CapGroupProcedureTimer())) {
    btif_cap_check_and_cancel_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
    tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
    if (pending_cmd == A2DP_CTRL_CMD_STOP ||
       pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
      btif_cap_source_on_suspended(A2DP_CTRL_ACK_SUCCESS);
    } else if (pending_cmd == A2DP_CTRL_CMD_START) {
      btif_cap_on_started(A2DP_CTRL_ACK_SUCCESS);
    } else {
      BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
    }
  }
#if 0
  if ((btif_cap_initiator.GetGroupLockStatus(peer_.SetId()) != BtifCapInitiator::kFlagStatusUnknown) &&
       alarm_is_scheduled(btif_cap_initiator.CapGroupProcedureTimer())) {
    BTIF_TRACE_DEBUG("%s: All locked and start requested device have started, ack mm audio", __func__);
    //in this case, we need to change channel mode to stereo
    btif_cap_check_and_cancel_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
    tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
    if (pending_cmd == A2DP_CTRL_CMD_STOP ||
       pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
      btif_cap_source_on_suspended(A2DP_CTRL_ACK_SUCCESS);
    } else if (pending_cmd == A2DP_CTRL_CMD_START) {
      btif_cap_on_started(A2DP_CTRL_ACK_SUCCESS);
    } else {
      BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
    }
    btif_cap_check_and_start_lock_release_timer(btif_cap_initiator.MusicActiveCSetId());
  }

  //Start the lock release timer here.
  if ((btif_cap_initiator.MusicActiveCSetId() != INVALID_SET_ID) &&
      (btif_cap_initiator.GetGroupLockStatus(btif_cap_initiator.MusicActiveCSetId()) == BtifCapInitiator::kFlagStatusLocked)) {
    BTIF_TRACE_DEBUG("%s: ", __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str());
    btif_cap_check_and_start_lock_release_timer(btif_cap_initiator.MusicActiveCSetId());
  }
  if (!btif_cap_initiator.IsMusicActiveGroupStarted()) {
    if (peer_.SetId() == btif_cap_initiator.MusicActiveCSetId())
      btif_cap_initiator.SetMusicActiveGroupStarted(true);
  }
#endif

}

void BtifCapStateMachine::StateStarted::OnExit() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());
}

bool BtifCapStateMachine::StateStarted::ProcessEvent(uint32_t event,
                                                    void* p_data) {
  tBTIF_CAP* p_cap = (tBTIF_CAP*)p_data;

  BTIF_TRACE_DEBUG("%s: Peer %s : event=%s flags=%s music_active_peer=%s voice_active_peer=%s",
                   __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
                   BtifCapEvent::EventName(event).c_str(),
                   peer_.FlagsToString().c_str(),
                   logbool(peer_.IsPeerActiveForMusic()).c_str(),
                   logbool(peer_.IsPeerActiveForVoice()).c_str());

  switch (event) {

#if 0
    case BTIF_CAP_START_STREAM_REQ_EVT: //should not come
      LOG_INFO(LOG_TAG, "%s: Peer %s : event=%s flags=%s", __PRETTY_FUNCTION__,
               peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),
               peer_.FlagsToString().c_str());
      // We were started remotely, just ACK back the local request
      if (peer_.IsSink()) btif_cap_on_started(peer_.PeerAddress(), nullptr);
      break;
#endif

    // FIXME -- use suspend = true always to work around issue with BTA CAP
    case BTIF_CAP_STOP_STREAM_REQ_EVT:
    case BTIF_CAP_SUSPEND_STREAM_REQ_EVT: {
      //tBTIF_CAP_STATUS status = (uint8_t)p_cap->state_info.stream_state;
      /*int contextType = p_cap->state_info.stream_type.type;
      LOG_INFO(LOG_TAG, "%s: Peer %s : event=%s flags=%s", __PRETTY_FUNCTION__,
               peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),
               peer_.FlagsToString().c_str());
      if(contextType == CONTEXT_TYPE_MUSIC) {
        // Set pending flag to ensure the BTIF task is not trying to restart
        // the stream while suspend is in progress.
        peer_.SetFlags(BtifCapPeer::kFlagPendingLocalSuspend);

        // If we were remotely suspended but suspend locally, local suspend
        // always overrides.
        peer_.ClearFlags(BtifCapPeer::kFlagRemoteSuspend);

        if (peer_.IsAcceptor() &&
            (peer_.IsPeerActiveForMusic() || !btif_cap_stream_started_ready())) {
          // Immediately stop transmission of frames while suspend is pending
        }
      } else if (contextType == CONTEXT_TYPE_VOICE) {
        //do somehting for voice
      }*/
      LOG_INFO(LOG_TAG, "%s: Peer %s : event=%s flags=%s", __PRETTY_FUNCTION__,
               peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),
               peer_.FlagsToString().c_str());
      peer_.SetFlags(BtifCapPeer::kFlagPendingLocalSuspend);
      StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                           .audio_context = CONTENT_TYPE_MEDIA,
                           .direction = ASE_DIRECTION_SINK
                          };
      std::vector<StreamType> stop_streams;
      stop_streams.push_back(type_1);
      if (!sUcastClientInterface) break;
        sUcastClientInterface->Stop(peer_.PeerAddress(), stop_streams);
    }
    break;

    case BTIF_CAP_DISCONNECT_REQ_EVT: {
      int contextType = p_cap->state_info.stream_type.type;
      LOG_INFO(LOG_TAG, "%s: Peer %s : event=%s flags=%s contextType=%d", __PRETTY_FUNCTION__,
               peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),
               peer_.FlagsToString().c_str(), contextType);

      StreamType type_1 = {.type = CONTENT_TYPE_MEDIA,
                           .audio_context = CONTENT_TYPE_MEDIA,
                           .direction = ASE_DIRECTION_SINK
                          };
      std::vector<StreamType> disconnect_streams;
      disconnect_streams.push_back(type_1);
      if (!sUcastClientInterface) break;
        sUcastClientInterface->Disconnect(peer_.PeerAddress(), disconnect_streams);
      // Inform the application that we are disconnecting
      btif_report_connection_state(peer_.PeerAddress(),
                                   BTCAP_CONNECTION_STATE_DISCONNECTING, CONTEXT_TYPE_MUSIC);
      peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateClosing);
    }
    break;

    case BTA_CAP_STOP_EVT: {///Need to check stopping/stopped evnt
      int contextType = p_cap->state_info.stream_type.type;
      LOG_INFO(LOG_TAG, "%s: Peer %s : event=%s flags=%s", __PRETTY_FUNCTION__,
               peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),
               peer_.FlagsToString().c_str());
      if (contextType == CONTENT_TYPE_MEDIA) {
        BTIF_TRACE_DEBUG("%s: STOPPING event came from BAP, ignore", __func__);
      } else if (contextType == CONTEXT_TYPE_VOICE) {
        // TODO
      }
    }
    break;

    case BTA_CAP_DISCONNECT_EVT: {
      int contextType = p_cap->state_info.stream_type.type;
      LOG_INFO(LOG_TAG, "%s: Peer %s : event=%s flags=%s, contextType=%d", __PRETTY_FUNCTION__,
               peer_.PeerAddress().ToString().c_str(),
               BtifCapEvent::EventName(event).c_str(),
               peer_.FlagsToString().c_str(), contextType);
      //tBTIF_CAP_STATUS status = p_cap->cap_connect.streams_info.StreamState;
      if (p_cap->state_info.stream_state == StreamState::DISCONNECTED) {
        // Inform the application that we are disconnected
        btif_report_connection_state(peer_.PeerAddress(),
                                     BTCAP_CONNECTION_STATE_DISCONNECTED, CONTEXT_TYPE_MUSIC);
      } else if (p_cap->state_info.stream_state == StreamState::DISCONNECTING) {
        BTIF_TRACE_DEBUG("%s: remote initiated disconnection, update disconnecting", __func__);
        btif_report_connection_state(peer_.PeerAddress(),
                                     BTCAP_CONNECTION_STATE_DISCONNECTING, CONTEXT_TYPE_MUSIC);
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateClosing);
        break;
      }
      if (contextType == CONTENT_TYPE_MEDIA)
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);
    }
    break;

    case BTA_CAP_CONNECT_EVT: {// above evnt can come and handle for voice/media case
      tBTIF_CAP_STATUS status = (uint8_t)p_cap->state_info.stream_state;
      int contextType = p_cap->state_info.stream_type.type;

      LOG_INFO(
          LOG_TAG, "%s: Peer %s : event=%s status=%d context=%d",
          __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
          BtifCapEvent::EventName(event).c_str(),status, contextType);
      if (peer_.CheckFlags(BtifCapPeer::kFlagPendingLocalSuspend)) {
        peer_.ClearFlags(BtifCapPeer::kFlagPendingLocalSuspend);
        BTIF_TRACE_DEBUG("%s: peer device is suspended, send MM any pending ACK", __func__);
        tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
        if (pending_cmd == A2DP_CTRL_CMD_STOP ||
         pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
         btif_cap_source_on_suspended(A2DP_CTRL_ACK_SUCCESS);
        } else if (pending_cmd == A2DP_CTRL_CMD_START) {
          btif_cap_on_started(A2DP_CTRL_ACK_SUCCESS);
        } else {
         BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
        }
      }
      if (alarm_is_scheduled(btif_cap_initiator.CapGroupProcedureTimer()))
        btif_cap_check_and_cancel_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
      btif_report_audio_state(peer_.PeerAddress(), BTCAP_AUDIO_STATE_STOPPED, CONTEXT_TYPE_MUSIC);
      peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateOpened);
    } break;

    case BTIF_CAP_RECONFIG_REQ_EVT: {
        isReconfiguring = true;
        std::vector<StreamReconfig> reconf_streams;
        StreamReconfig reconf_info;
        reconf_info.stream_type.type = p_cap->cap_reconfig.streams_info.stream_type.type;
        // TODO to change audio context based on use case ( media or gaming )
        reconf_info.stream_type.audio_context =
                         p_cap->cap_reconfig.streams_info.stream_type.type;
        reconf_info.reconf_type = p_cap->cap_reconfig.streams_info.reconf_type;
        reconf_info.stream_type.direction = p_cap->cap_reconfig.streams_info.stream_type.direction;
        reconf_info.codec_qos_config_pair = p_cap->cap_reconfig.streams_info.codec_qos_config_pair;
        reconf_streams.push_back(reconf_info);
        if (!sUcastClientInterface) break;
          sUcastClientInterface->Reconfigure(peer_.PeerAddress(), reconf_streams);
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateReconfiguring);
    }
    break;
    default:
      BTIF_TRACE_WARNING("%s: Peer %s : Unhandled event=%s",
                         __PRETTY_FUNCTION__,
                         peer_.PeerAddress().ToString().c_str(),
                         BtifCapEvent::EventName(event).c_str());
      return false;
  }

  return true;
}

void BtifCapStateMachine::StateReconfiguring::OnEnter() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());

// todo
  if (peer_.IsPeerActiveForMusic()) {
   // if (peer_.IsAcceptor()) {
      // Immediately stop transmission of frames
     // btif_cap_source_set_tx_flush(true);
      // Wait for Audio Flinger to stop A2DP
   // }
  }
}

void BtifCapStateMachine::StateReconfiguring::OnExit() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());
}

bool BtifCapStateMachine::StateReconfiguring::ProcessEvent(uint32_t event,
                                                    void* p_data) {
  tBTIF_CAP* p_cap = (tBTIF_CAP*)p_data;
  BTIF_TRACE_DEBUG("%s: Peer %s : event=%s flags=%s music_active_peer=%s voice_active_peer=%s",
                   __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
                   BtifCapEvent::EventName(event).c_str(),
                   peer_.FlagsToString().c_str(),
                   logbool(peer_.IsPeerActiveForMusic()).c_str(),
                   logbool(peer_.IsPeerActiveForVoice()).c_str());

  switch (event) {
    case BTIF_CAP_SUSPEND_STREAM_REQ_EVT:

    case BTA_CAP_STOP_EVT:
    case BTIF_CAP_STOP_STREAM_REQ_EVT:
   //   if (peer_.IsPeerAcriveForMusic()) {
   //     btif_cap_on_stopped(nullptr);
    //  }
      break;

    case BTA_CAP_RECONFIG_EVT: {
        uint8_t status = (uint8_t)p_cap->state_info.stream_state;
        LOG_INFO(
            LOG_TAG, "%s: Peer %s : event=%s flags=%s status=%d",
            __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
            BtifCapEvent::EventName(event).c_str(), peer_.FlagsToString().c_str(),
            status);

        if (p_cap->state_info.stream_state == StreamState::RECONFIGURING) {
          BTIF_TRACE_DEBUG("%s: received reconfiguring state from BAP, ignore", __func__);
        }
    } break;

    case BTA_CAP_CONNECT_EVT: {
        uint8_t status = (uint8_t)p_cap->state_info.stream_state;
        LOG_INFO(
            LOG_TAG, "%s: Peer %s : event=%s flags=%s status=%d",
            __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
            BtifCapEvent::EventName(event).c_str(), peer_.FlagsToString().c_str(),
            status);
        if ((p_cap->state_info.stream_state == StreamState::CONNECTED) && isReconfiguring) {
          CodecConfig callback_config = {CodecIndex::CODEC_INDEX_SOURCE_LC3, CodecPriority::CODEC_PRIORITY_DEFAULT,
                                         CodecSampleRate::CODEC_SAMPLE_RATE_48000,
                                         CodecBPS::CODEC_BITS_PER_SAMPLE_24,
                                         CodecChannelMode::CODEC_CHANNEL_MODE_MONO, 0, 0, 0, 0};
          btif_cap_report_source_codec_state(peer_.PeerAddress(), callback_config,
                                             unicast_codecs_capabilities,
                                             unicast_codecs_capabilities, CONTEXT_TYPE_MUSIC);
          isReconfiguring = false;
          peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateOpened);
        }
    } break;

    case BTA_CAP_DISCONNECT_EVT: {
      // Inform the application that we are disconnecting
      int contextType = p_cap->state_info.stream_type.type;
      btif_report_connection_state(peer_.PeerAddress(),
                                   BTCAP_CONNECTION_STATE_DISCONNECTED, CONTEXT_TYPE_MUSIC);
      if (!sUcastClientInterface) break;
       // sUcastClientInterface->Reconfigure(peer_.PeerAddress(), peer_.GetStreamReconfigInfo());
      if (contextType == CONTEXT_TYPE_MUSIC_VOICE)
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);

    }
    break;

    default:
      BTIF_TRACE_WARNING("%s: Peer %s : Unhandled event=%s",
                         __PRETTY_FUNCTION__,
                         peer_.PeerAddress().ToString().c_str(),
                         BtifCapEvent::EventName(event).c_str());
      return false;
  }
  return true;
}

void BtifCapStateMachine::StateClosing::OnEnter() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());

  if (peer_.IsPeerActiveForMusic() &&
      btif_cap_initiator.IsOtherSetPeersIdle(peer_.PeerAddress(), peer_.SetId())) {
    if (peer_.IsAcceptor()) {
      // Immediately stop transmission of frames
    //  btif_cap_source_set_tx_flush(true);
      // Wait for Audio Flinger to stop A2DP
    }
  }
}

void BtifCapStateMachine::StateClosing::OnExit() {
  BTIF_TRACE_DEBUG("%s: Peer %s", __PRETTY_FUNCTION__,
                   peer_.PeerAddress().ToString().c_str());
}

bool BtifCapStateMachine::StateClosing::ProcessEvent(uint32_t event,
                                                    void* p_data) {
  tBTIF_CAP* p_cap = (tBTIF_CAP*)p_data;
  BTIF_TRACE_DEBUG("%s: Peer %s : event=%s flags=%s music_active_peer=%s voice_active_peer=%s",
                   __PRETTY_FUNCTION__, peer_.PeerAddress().ToString().c_str(),
                   BtifCapEvent::EventName(event).c_str(),
                   peer_.FlagsToString().c_str(),
                   logbool(peer_.IsPeerActiveForMusic()).c_str(),
                   logbool(peer_.IsPeerActiveForVoice()).c_str());

  switch (event) {
    case BTIF_CAP_SUSPEND_STREAM_REQ_EVT:

    case BTA_CAP_STOP_EVT:
    case BTIF_CAP_STOP_STREAM_REQ_EVT:

      break;

    case BTA_CAP_DISCONNECT_EVT: {
      // Inform the application that we are disconnecting
      //int contextType = p_cap->state_info.stream_type.type;
      if (p_cap->state_info.stream_state == StreamState::DISCONNECTED) {
        // Report the connection state to the application
        btif_report_connection_state(peer_.PeerAddress(), BTCAP_CONNECTION_STATE_DISCONNECTED, CONTEXT_TYPE_MUSIC);
        // Change state to OPENED
        BTIF_TRACE_DEBUG("%s: received disconnected state from BAP, move in idle state", __func__);
        peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);
      } else if (p_cap->state_info.stream_state == StreamState::DISCONNECTING) {
        BTIF_TRACE_DEBUG("%s: received disconnecting state from BAP, ignore", __func__);
        //ignore
      }
    }
    break;

    default:
      BTIF_TRACE_WARNING("%s: Peer %s : Unhandled event=%s",
                         __PRETTY_FUNCTION__,
                         peer_.PeerAddress().ToString().c_str(),
                         BtifCapEvent::EventName(event).c_str());
      peer_.StateMachine().TransitionTo(BtifCapStateMachine::kStateIdle);
      return false;
  }
  return true;
}

/**
 * Report the A2DP connection state
 *
 * @param peer_address the peer address
 * @param state the connection state
 */
static void btif_report_connection_state(const RawAddress& peer_address,
                                         btcap_connection_state_t state, uint16_t contextType) {
  LOG_INFO(LOG_TAG, "%s: peer_address=%s state=%d contextType=%d", __func__,
           peer_address.ToString().c_str(), state, contextType);

  if (btif_cap_initiator.Enabled()) {
    do_in_jni_thread(FROM_HERE,
                     Bind(btif_cap_initiator.Callbacks()->connection_state_cb,
                                peer_address, state, contextType));
  }
}

/**
 * Report the audio state of the A2DP connection.
 * The state is updated when either the remote ends starts streaming
 * (Started state) or whenever it transitions out of Started state
 * (to Opened or Streaming state).
 *
 * @param peer_address the peer address
 * @param state the audio state
 */
static void btif_report_audio_state(const RawAddress& peer_address,
                                    btcap_audio_state_t state, uint16_t contextType) {
  LOG_INFO(LOG_TAG, "%s: peer_address=%s state=%d contextType=%d", __func__,
           peer_address.ToString().c_str(), state, contextType);

  if (btif_cap_initiator.Enabled()) {
    do_in_jni_thread(FROM_HERE,
                     Bind(btif_cap_initiator.Callbacks()->audio_state_cb,
                                peer_address, state, contextType));
  }
}

void btif_cap_report_source_codec_state(
    const RawAddress& peer_address,
    const CodecConfig& codec_config,
    const std::vector<CodecConfig>& codecs_local_capabilities,
    const std::vector<CodecConfig>&
        codecs_selectable_capabilities, int contextType) {
  BTIF_TRACE_EVENT("%s: peer_address=%s contextType=%d", __func__,
                   peer_address.ToString().c_str(), contextType);
  if (btif_cap_initiator.Enabled()) {
    do_in_jni_thread(FROM_HERE,
                    Bind(btif_cap_initiator.Callbacks()->audio_config_cb, peer_address,
                         codec_config, codecs_local_capabilities,
                         codecs_selectable_capabilities, contextType));
  }
}

static void btif_cap_handle_evt(uint16_t event, char* p_param) {
  BtifCapPeer* peer = nullptr;
  RawAddress *bt_addr = nullptr;
  BTIF_TRACE_DEBUG("Handle the CAP event = %x ", event);
  switch (event) {
    case BTIF_CAP_DISCONNECT_REQ_EVT: {
        bt_addr = (RawAddress *)p_param;
        peer = btif_cap_initiator.FindOrCreatePeer(*bt_addr);
        break;
    }
    case BTIF_CAP_START_STREAM_REQ_EVT:
    case BTIF_CAP_SUSPEND_STREAM_REQ_EVT:
    case BTIF_CAP_STOP_STREAM_REQ_EVT: {
        tBTIF_CAP_CONN_DISC* p_cap = (tBTIF_CAP_CONN_DISC*)p_param;
        peer = btif_cap_initiator.FindOrCreatePeer(p_cap->bd_addr);
        if (peer == nullptr) {
        BTIF_TRACE_ERROR(
            "%s: Cannot find peer for peer_address=%s"
            ": event dropped: %s",
            __func__, p_cap->bd_addr.ToString().c_str(),
            event);
        return;
        }
    } break;
    case BTA_CAP_DISCONNECT_EVT:
    case BTA_CAP_CONNECT_EVT:
    case BTA_CAP_START_EVT:
    case BTA_CAP_STOP_EVT:
    case BTA_CAP_RECONFIG_EVT: {
        tBTA_CAP_STATE_INFO* p_cap = (tBTA_CAP_STATE_INFO*)p_param;
        peer = btif_cap_initiator.FindOrCreatePeer(p_cap->bd_addr);
        if (peer == nullptr) {
        BTIF_TRACE_ERROR(
            "%s: Cannot find or create peer for peer_address=%s"
            ": event dropped: %s",
            __func__, p_cap->bd_addr.ToString().c_str(),
            event);
        return;
        }
    } break;
    case BTA_CAP_CONFIG_EVT: {
        tBTA_CAP_CONFIG_INFO* p_cap = (tBTA_CAP_CONFIG_INFO*)p_param;
        peer = btif_cap_initiator.FindPeer(p_cap->bd_addr);
        if (peer == nullptr) {
        BTIF_TRACE_ERROR(
            "%s: Cannot find or create peer for peer_address=%s"
            ": event dropped: %s",
            __func__, p_cap->bd_addr.ToString().c_str(),
            event);
        return;
        }
    } break;
    case BTIF_CAP_RECONFIG_REQ_EVT: {
        tBTIF_CAP_RECONFIG* p_cap = (tBTIF_CAP_RECONFIG*)p_param;
        peer = btif_cap_initiator.FindPeer(p_cap->bd_addr);
        if (peer == nullptr) {
        BTIF_TRACE_ERROR(
            "%s: Cannot find or create peer for peer_address=%s"
            ": event dropped: %s",
            __func__, p_cap->bd_addr.ToString().c_str(),
            event);
        return;
        }
    } break;
    default :
        BTIF_TRACE_DEBUG("UNHandled CAP event = %x ", event);
        break;
  }
  peer->StateMachine().ProcessEvent(event, (void*)p_param);
}

/**
 * Process BTA CSIP events. The processing is done on the JNI
 * thread.
 *
 * @param peer_sep the corresponding peer's SEP: AVDT_TSEP_SRC if the peer
 * is A2DP Source, or CAP_TSEP_SNK if the peer is A2DP Sink.
 * @param btif_av_event the corresponding event
 */
static void btif_cap_handle_bta_csip_event(uint16_t evt, char* p_param) {
  //RawAddress peer_address = RawAddress::kEmpty;
  BtifCsipEvent btif_csip_event(evt, p_param, sizeof(tBTA_CSIP_DATA));
  tBTA_CSIP_EVT event = btif_csip_event.Event();
  //std::vector<RawAddress>::iterator itr;
  tBTA_CSIP_DATA* p_data = (tBTA_CSIP_DATA*)btif_csip_event.Data();
  BTIF_TRACE_DEBUG("%s: event=%s", __func__, btif_csip_event.ToString().c_str());

  switch (event) {
    case BTA_CSIP_LOCK_STATUS_CHANGED_EVT: {
      const tBTA_LOCK_STATUS_CHANGED& lock_status_param = p_data->lock_status_param;
      BTIF_TRACE_DEBUG("%s: app_id=%d, set_id=%d, status=%d ", __func__,
                       lock_status_param.app_id, lock_status_param.set_id,
                       lock_status_param.status);

      std::vector<RawAddress> set_members =lock_status_param.addr;

      for (int j = 0; j < (int)set_members.size(); j++) {
        BTIF_TRACE_DEBUG("%s: address =%s", __func__, set_members[j].ToString().c_str());
      }

      BTIF_TRACE_DEBUG("%s: Get current lock status: %d ", __func__,
                        btif_cap_initiator.GetGroupLockStatus(lock_status_param.set_id));
      if (btif_cap_initiator.GetGroupLockStatus(lock_status_param.set_id) == BtifCapInitiator::kFlagStatusPendingLock) {
        BTIF_TRACE_DEBUG("%s: lock was awaited for this set ", __func__);
      }

      if (btif_cap_initiator.GetGroupLockStatus(lock_status_param.set_id) == BtifCapInitiator::kFlagStatusPendingUnlock) {
        BTIF_TRACE_DEBUG("%s: Unlock was awaited for this set ", __func__);
      }

      BTIF_TRACE_DEBUG("%s: Get CSIP app id: %d ", __func__,
                        btif_cap_initiator.GetCsipAppId());
      if (btif_cap_initiator.GetCsipAppId() != lock_status_param.app_id) {
        BTIF_TRACE_DEBUG("%s: app id mismatch ERROR!!! ", __func__);
        tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
        if (pending_cmd == A2DP_CTRL_CMD_STOP ||
           pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
          btif_cap_source_on_suspended(A2DP_CTRL_ACK_FAILURE);
        } else if (pending_cmd == A2DP_CTRL_CMD_START) {
          btif_cap_on_started(A2DP_CTRL_ACK_FAILURE);
        } else {
          BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
        }
        return;
      }

      switch (lock_status_param.status) {
        case LOCK_RELEASED:
            BTIF_TRACE_DEBUG("%s: unlocked attempt succeeded ", __func__);
            btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusUnlocked);
            break;
        case LOCK_RELEASED_TIMEOUT:
            BTIF_TRACE_DEBUG("%s: peer unlocked due to timeout ", __func__);
            //in this case evaluate which device has sent TO and how to use it ?
            btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusUnlocked);
            break;
        case ALL_LOCKS_ACQUIRED:
            btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusLocked);
            btif_cap_handle_csip_status_locked(lock_status_param.addr, lock_status_param.set_id);
            BTIF_TRACE_DEBUG("%s: All locks acquired ", __func__);
            break;
        case SOME_LOCKS_ACQUIRED_REASON_TIMEOUT:
            //proceed to continue use case;
        /*case SOME_LOCKS_ACQUIRED_REASON_DISC:
            //proceed to continue use case;
            BTIF_TRACE_DEBUG("%s: locked attempt succeeded with status = %d", __func__, lock_status_param.status);
            BTIF_TRACE_DEBUG("%s: locked set member count = %d, setsize = %d",
                                      __func__, (lock_status_param.addr).size(), setSize);
            btif_cap_initiator.music_active_set_locked_dev_count_ += (lock_status_param.addr).size();
            btif_cap_initiator.locked_devices.insert(btif_cap_initiator.locked_devices.end(),
                                 lock_status_param.addr.begin(), lock_status_param.addr.end());
            btif_cap_handle_csip_status_locked(lock_status_param.addr, lock_status_param.set_id);
            if (btif_cap_initiator.music_active_set_locked_dev_count_ < setSize) {
              btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusSubsetLocked);
            } else {
              btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusLocked);
            }
            break;*/
        case LOCK_DENIED: {
            //proceed to discontinue use case;
            tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
            if (pending_cmd == A2DP_CTRL_CMD_STOP ||
               pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
              btif_cap_source_on_suspended(A2DP_CTRL_ACK_FAILURE);
            } else if (pending_cmd == A2DP_CTRL_CMD_START) {
              btif_cap_on_started(A2DP_CTRL_ACK_FAILURE);
            } else {
              BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
            }
            btif_cap_check_and_cancel_group_procedure_timer(lock_status_param.set_id);
            btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusUnlocked);
        } break;
        case INVALID_REQUEST_PARAMS: {
            BTIF_TRACE_DEBUG("%s: invalid lock request ", __func__);
            tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
            if (pending_cmd == A2DP_CTRL_CMD_STOP ||
               pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
              btif_cap_source_on_suspended(A2DP_CTRL_ACK_FAILURE);
            } else if (pending_cmd == A2DP_CTRL_CMD_START) {
              btif_cap_on_started(A2DP_CTRL_ACK_FAILURE);
            } else {
              BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
            }
            btif_cap_check_and_cancel_group_procedure_timer(lock_status_param.set_id);
            if (btif_cap_initiator.GetGroupLockStatus(lock_status_param.set_id) == BtifCapInitiator::kFlagStatusPendingLock)
              btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusUnlocked);
            else
              btif_cap_initiator.SetOrUpdateGroupLockStatus(lock_status_param.set_id, BtifCapInitiator::kFlagStatusLocked);
        } break;
        default:
        break;
      }
    } break;
    case BTA_CSIP_SET_MEMBER_FOUND_EVT: {
      const tBTA_SET_MEMBER_FOUND& set_member_param = p_data->set_member_param;
      BTIF_TRACE_DEBUG("%s: set_id=%d, uuid=%d ", __func__,
                     set_member_param.set_id,
                     set_member_param.uuid);
    } break;

    case BTA_CSIP_LOCK_AVAILABLE_EVT: {
      const tBTA_LOCK_AVAILABLE& lock_available_param = p_data->lock_available_param;
      BTIF_TRACE_DEBUG("%s: app_id=%d, set_id=%d ", __func__,
                   lock_available_param.app_id, lock_available_param.set_id);
    } break;
  }
}

static void btif_cap_handle_csip_status_locked(std::vector<RawAddress> addr, uint8_t setId) {
  if (addr.empty()) {
    BTIF_TRACE_ERROR("%s: vector size is empty", __func__);
    return;
  }
  tA2DP_CTRL_CMD pending_cmd;// = A2DP_CTRL_CMD_START;//TODO: change to None
  pending_cmd =  btif_ahim_get_pending_command();
  std::vector<RawAddress>::iterator itr;
  int req = 0;
  if (pending_cmd == A2DP_CTRL_CMD_START) {
    req = BTIF_CAP_START_STREAM_REQ_EVT;
  } else if (pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
    req = BTIF_CAP_SUSPEND_STREAM_REQ_EVT;
  } else if (pending_cmd == A2DP_CTRL_CMD_STOP) {
    req = BTIF_CAP_STOP_STREAM_REQ_EVT;
  } else {
    BTIF_TRACE_EVENT("%s: No pending command, check if this list of peers belong to MusicActive streaming started group", __func__);
//if (btif_cap_initiator.IsMusicActiveGroupStarted() && (setId == btif_cap_initiator.MusicActiveCSetId()))
//req = BTIF_CAP_START_STREAM_REQ_EVT;
  }
  if (req) {
    for (itr = addr.begin(); itr != addr.end(); itr++) {
      btif_cap_initiator_dispatch_sm_event(*itr, static_cast<btif_cap_sm_event_t>(req));
    }
  }
//  BtifCapPeer* peer_ = btif_cap_initiator.FindPeer(peer_address);
  /*if ((peer_.IsPeerActiveForMusic() || !btif_cap_stream_started_ready())) {
    // Immediately stop transmission of frames while suspend is pending
    if (req == BTIF_CAP_STOP_STREAM_REQ_EVT) {
      //btif_cap_on_stopped(nullptr);
    } else if (req == BTIF_CAP_SUSPEND_STREAM_REQ_EVT) {
      // ensure tx frames are immediately suspended
      //btif_cap_source_set_tx_flush(true);
    }
  }*/
}

static void btif_cap_check_and_start_group_procedure_timer(uint8_t setId) {
  uint8_t *arg = NULL;
  arg = (uint8_t *) osi_malloc(sizeof(uint8_t));
  BTIF_TRACE_DEBUG("%s: ", __func__);
  btif_cap_check_and_cancel_group_procedure_timer(setId);

  *arg = setId;
  alarm_set_on_mloop(btif_cap_initiator.CapGroupProcedureTimer(),
                     BtifCapInitiator::kTimeoutCapGroupProcedureMs,
                     btif_cap_initiator_group_procedure_timer_timeout,
                     (void*) arg);

}

static void btif_cap_check_and_cancel_group_procedure_timer(uint8_t setId) {
  if (alarm_is_scheduled(btif_cap_initiator.CapGroupProcedureTimer())) {
    BTIF_TRACE_ERROR("%s: cap group procedure already running for setId = %d, cancel", __func__, setId);
    alarm_cancel(btif_cap_initiator.CapGroupProcedureTimer());
  }
}

static void btif_cap_initiator_group_procedure_timer_timeout(void *data) {
  BTIF_TRACE_DEBUG("%s: ", __func__);
  tBTA_CSIP_CSET cset_info; // need to do memset ?
  memset(&cset_info, 0, sizeof(tBTA_CSIP_CSET));
  std::vector<RawAddress> streaming_devices;
  std::vector<RawAddress> non_streaming_devices;
  uint8_t *arg = (uint8_t*) data;
  if (!arg) {
    BTIF_TRACE_ERROR("%s: coordinate arg is null, return", __func__);
    return;
  }
  uint8_t setId = *arg;
  if (setId == INVALID_SET_ID) {
    BTIF_TRACE_ERROR("%s: coordinate SetId is invalid, return", __func__);
    if (arg) osi_free(arg);
    return;
  }

  cset_info = BTA_CsipGetCoordinatedSet(setId);
  if (cset_info.size == 0) {
    BTIF_TRACE_ERROR("%s: CSET info size is zero, return", __func__);
    if (arg) osi_free(arg);
    return;
  }
  std::vector<RawAddress>::iterator itr;
  BTIF_TRACE_DEBUG("%s: size of set members %d", __func__, (cset_info.set_members).size());
  if ((cset_info.set_members).size() > 0) {
    for (itr =(cset_info.set_members).begin(); itr != (cset_info.set_members).end(); itr++) {
      //BTIF_TRACE_DEBUG("%s: address = %s", __func__, itr->ToString().c_str());
      BtifCapPeer* peer = btif_cap_initiator.FindPeer(*itr);
      if ((peer == nullptr) || (peer != nullptr && !peer->IsStreaming())) {
        non_streaming_devices.push_back(*itr);
      } else {
        streaming_devices.push_back(*itr);
      }
    }
  }

  if (streaming_devices.size() > 0) {
    tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
    if (pending_cmd == A2DP_CTRL_CMD_STOP ||
       pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
      btif_cap_source_on_suspended(A2DP_CTRL_ACK_SUCCESS);
    } else if (pending_cmd == A2DP_CTRL_CMD_START) {
      btif_cap_on_started(A2DP_CTRL_ACK_SUCCESS);
    } else {
      BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
    }
    BTIF_TRACE_DEBUG("%s: Get music active setid: %d", __func__,
                        btif_cap_initiator.MusicActiveCSetId());
    btif_cap_check_and_start_lock_release_timer(btif_cap_initiator.MusicActiveCSetId());
    if (streaming_devices.size() < (cset_info.set_members).size()) {
      // this case should continue with mono mode since all set members are not streaming
    }
  } else {
    tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
    if (pending_cmd == A2DP_CTRL_CMD_STOP ||
       pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
      btif_cap_source_on_suspended(A2DP_CTRL_ACK_FAILURE);
    } else if (pending_cmd == A2DP_CTRL_CMD_START) {
      btif_cap_on_started(A2DP_CTRL_ACK_FAILURE);
    } else {
      BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
    }
  }

  if (non_streaming_devices.size() > 0) //do we need to unlock and then disconnect ??
   // le_Acl_disconnect (non_streaming_devices);

  if (arg) osi_free(arg);
}

static void btif_cap_check_and_start_lock_release_timer(uint8_t setId) {
  uint8_t *arg = NULL;
  arg = (uint8_t *) osi_malloc(sizeof(uint8_t));

  btif_cap_check_and_cancel_lock_release_timer(setId);

  *arg = setId;
  alarm_set_on_mloop(btif_cap_initiator.MusicSetLockReleaseTimer(),
                           BtifCapPeer::kTimeoutLockReleaseMs,
                           btif_cap_initiator_lock_release_timer_timeout,
                           (void*) arg);
}

static void btif_cap_check_and_cancel_lock_release_timer(uint8_t setId) {
  if (alarm_is_scheduled(btif_cap_initiator.MusicSetLockReleaseTimer())) {
    BTIF_TRACE_ERROR("%s: lock release already running for setId = %d, cancel ", __func__, setId);
    alarm_cancel(btif_cap_initiator.MusicSetLockReleaseTimer());
  }
}

static void btif_cap_initiator_lock_release_timer_timeout(void *data) {
  uint8_t *arg = (uint8_t*) data;
  if (!arg) {
    BTIF_TRACE_ERROR("%s: coordinate arg is null, return", __func__);
    return;
  }
  uint8_t setId = *arg;
  if (setId == INVALID_SET_ID) {
    BTIF_TRACE_ERROR("%s: coordinate SetId is invalid, return", __func__);
    if (arg) osi_free(arg);
    return;
  }
  if ((btif_cap_initiator.GetGroupLockStatus(setId) != BtifCapInitiator::kFlagStatusLocked) ||
      (btif_cap_initiator.GetGroupLockStatus(setId) != BtifCapInitiator::kFlagStatusSubsetLocked)) {
    BTIF_TRACE_ERROR("%s: SetId = %d Lock Status = %d returning",
                      __func__, setId, btif_cap_initiator.GetGroupLockStatus(setId));
    if (arg) osi_free(arg);
    return;
  }
  if (!btif_cap_request_csip_unlock(setId)) {
    BTIF_TRACE_ERROR("%s: error unlocking", __func__);
  }
  if (arg) osi_free(arg);
}

static void bta_csip_callback(tBTA_CSIP_EVT event, tBTA_CSIP_DATA* p_data) {
  BTIF_TRACE_DEBUG("%s: event: %d", __func__, event);
  btif_transfer_context(btif_cap_handle_bta_csip_event, event, (char*)p_data,
                        sizeof(tBTA_CSIP_DATA), NULL);
}

// Initializes the CAP interface for initiator mode
static bt_status_t init_cap_initiator(
    btcap_initiator_callbacks_t* callbacks, int max_connected_acceptors,
    const std::vector<CodecConfig>& codec_priorities) {
  BTIF_TRACE_EVENT("%s", __func__);
  return btif_cap_initiator.Init(callbacks, max_connected_acceptors,
                                 codec_priorities);
}

// Establishes the BAP connection with the remote acceptor device
static void connect_int(uint16_t uuid, char* p_param) {
    tBTIF_CAP_CONN_DISC connection;
    memset(&connection, 0, sizeof(tBTIF_CAP_CONN_DISC));
    memcpy(&connection, p_param, sizeof(connection));
    RawAddress peer_address = RawAddress::kEmpty;
    BtifCapPeer* peer = nullptr;
    peer_address = connection.bd_addr;
    if (uuid == CAP_UUID) {
      peer = btif_cap_initiator.FindOrCreatePeer(peer_address);
    }
    if (peer == nullptr) {
      BTIF_TRACE_ERROR("%s: peer is NULL", __func__);
      return;
    }
    peer->SetContextType(connection.contextType);
    peer->SetProfileType(connection.profileType);
    //peer->SetPrefContextType(preferredContext);
    peer->StateMachine().ProcessEvent(BTIF_CAP_CONNECT_REQ_EVT, &connection);
}

// Set the active peer for contexttype
static void set_cap_active_peer_int(const RawAddress& peer_address,
                                    uint16_t contextType,
                                    std::promise<void> peer_ready_promise) {
  BTIF_TRACE_EVENT("%s: peer_address=%s", __func__,
                   peer_address.ToString().c_str());
  /*BtifCapPeer* peer = btif_cap_initiator.FindPeer(peer_address);
  if (peer != nullptr && !peer->IsConnected()) {
    LOG(ERROR) << __func__ << ": Error setting " << peer->PeerAddress()
                           << " as active peer for " << contextType
                           << " context Type as its not connected";
    peer_ready_promise.set_value();
    return;
  }*/
  if (!btif_cap_initiator.SetCapActivePeer(peer_address, contextType,
                                           std::move(peer_ready_promise))) {
    BTIF_TRACE_ERROR("%s: Error setting %s as active Sink peer", __func__,
                     peer_address.ToString().c_str());
  }
}

static bt_status_t connect_cap_initiator(const RawAddress& peer_address,
                                         uint16_t contextType, uint16_t profileType,
                                         uint16_t preferredContext) {
  BTIF_TRACE_EVENT("%s: Peer %s contextType=%d profileType=%d preferredContext=%d", __func__,
    peer_address.ToString().c_str(), contextType, profileType, preferredContext);

  if (!btif_cap_initiator.Enabled()) {
    BTIF_TRACE_WARNING("%s: BTIF CAP Initiator is not enabled", __func__);
    return BT_STATUS_NOT_READY;
  }

  //RawAddress peer_address_copy(peer_address);
  tBTIF_CAP_CONN_DISC conn;
  conn.contextType = contextType;
  conn.profileType = profileType;
  conn.bd_addr = peer_address;
  return btif_transfer_context(connect_int, CAP_UUID,
                   (char*)&conn, sizeof(tBTIF_CAP_CONN_DISC), NULL);
}

static bt_status_t disconnect_cap_initiator(const RawAddress& peer_address,
                                                        uint16_t contextType) {
    BTIF_TRACE_EVENT("%s: Peer %s contextType=%d", __func__,
                     peer_address.ToString().c_str(), contextType);

  if (!btif_cap_initiator.Enabled()) {
    BTIF_TRACE_WARNING("%s: BTIF CAP Initiator is not enabled", __func__);
    return BT_STATUS_NOT_READY;
  }

  tBTIF_CAP_CONN_DISC disc;
  disc.bd_addr = peer_address;
  disc.contextType = contextType;
  btif_transfer_context(btif_cap_handle_evt, BTIF_CAP_DISCONNECT_REQ_EVT, (char*)&disc,
                        sizeof(tBTIF_CAP_CONN_DISC), NULL);

  return BT_STATUS_SUCCESS;
}

static bt_status_t set_active_cap_initiator(const RawAddress& peer_address,
                                            uint16_t contextType) {
  BTIF_TRACE_EVENT("%s: Peer %s contextType=%d", __func__,
                    peer_address.ToString().c_str(), contextType);
  if (!btif_cap_initiator.Enabled()) {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator is not enabled";
    return BT_STATUS_NOT_READY;
  }
  std::promise<void> peer_ready_promise;
  std::future<void> peer_ready_future = peer_ready_promise.get_future();
  set_cap_active_peer_int(peer_address, contextType,
                          std::move(peer_ready_promise));
  return BT_STATUS_SUCCESS;
}

static bt_status_t start_stream_cap_initiator(const RawAddress& peer_address,
                         uint16_t contextType) {
  LOG_INFO(LOG_TAG, "%s: Peer %s", __func__, peer_address.ToString().c_str());

  if (!btif_cap_initiator.Enabled()) {
    BTIF_TRACE_WARNING("%s: BTIF CAP Initiator is not enabled", __func__);
    return BT_STATUS_NOT_READY;
  }

  tBTIF_CAP_CONN_DISC start;
  start.bd_addr = peer_address;
  start.contextType = contextType;
  //start.profileType = profileType;
  btif_transfer_context(btif_cap_handle_evt, BTIF_CAP_START_STREAM_REQ_EVT, (char*)&start,
                        sizeof(tBTIF_CAP_CONN_DISC), NULL);
  return BT_STATUS_SUCCESS;
}

static bt_status_t stop_stream_cap_initiator(const RawAddress& peer_address,
                         uint16_t contextType) {
  LOG_INFO(LOG_TAG, "%s: Peer %s", __func__, peer_address.ToString().c_str());

  if (!btif_cap_initiator.Enabled()) {
    BTIF_TRACE_WARNING("%s: BTIF CAP Initiator is not enabled", __func__);
    return BT_STATUS_NOT_READY;
  }

  tBTIF_CAP_CONN_DISC stop;
  stop.bd_addr = peer_address;
  stop.contextType = contextType;
  //stop.profileType = profileType;
  btif_transfer_context(btif_cap_handle_evt, BTIF_CAP_STOP_STREAM_REQ_EVT, (char*)&stop,
                        sizeof(tBTIF_CAP_CONN_DISC), NULL);
  return BT_STATUS_SUCCESS;
}

static bt_status_t codec_config_cap_initiator(const RawAddress& peer_address,
                                std::vector<CodecConfig> codec_preferences,
                                uint16_t contextType, uint16_t profileType) {
  BTIF_TRACE_EVENT("%s", __func__);

  if (!btif_cap_initiator.Enabled()) {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator is not enabled";
    return BT_STATUS_NOT_READY;
  }

  if (peer_address.IsEmpty()) {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator, peer empty";
    return BT_STATUS_PARM_INVALID;
  }

  std::promise<void> peer_ready_promise;
  std::future<void> peer_ready_future = peer_ready_promise.get_future();
  bt_status_t status = BT_STATUS_SUCCESS;
  if (status == BT_STATUS_SUCCESS) {
    peer_ready_future.wait();
  } else {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator fails to config codec";
  }
  return status;
}

static bool change_context_type(const RawAddress& peer_address,
                                int msg) {
  BTIF_TRACE_DEBUG("%s: change_context_type string: %d", __func__, msg);
  tBTIF_CAP_RECONFIG data;
  if (!btif_cap_initiator.Enabled()) {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator is not enabled";
    return false;
  }

  if (peer_address.IsEmpty()) {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator, peer empty";
    return false;
  }
  BtifCapPeer* peer = btif_cap_initiator.FindPeer(peer_address);
  uint8_t cig_id;
  CodecQosConfig codec_qos_cfg;
  if (false/*Gaming tx && current context type is media*/) {
    auto it = cig_id_.find(peer_address);
    if (it == cig_id_.end() || it->second == INVALID_SET_ID) {
       BTIF_TRACE_ERROR(
           "%s: Cannot find peer id for peer_address=%s : ",
           __func__, peer_address.ToString().c_str());
    return false;
    }
    cig_id = it->second;
    data.bd_addr = peer_address;
    data.streams_info.stream_type.type = CONTENT_TYPE_MEDIA;
    data.streams_info.reconf_type = bluetooth::bap::ucast::StreamReconfigType::CODEC_CONFIG;
    data.streams_info.stream_type.direction = ASE_DIRECTION_SINK;
    data.streams_info.codec_qos_config_pair.push_back(codec_qos_cfg);
    select_best_codec_config(peer_address, MEDIA_CONTEXT, GMAP, &codec_qos_cfg.codec_config);
    print_codec_parameters(codec_qos_cfg.codec_config);
    peer->set_peer_media_codec_config(codec_qos_cfg.codec_config);
  } else if (false/*Gaming tx and Rx && current context type is media*/) {
    auto it = cig_id_.find(peer_address);
    if (it == cig_id_.end() || it->second == INVALID_SET_ID) {
       BTIF_TRACE_ERROR("%s: Cannot find peer id for peer_address=%s : ",
                        __func__, peer_address.ToString().c_str());
    return false;
    }
    cig_id = it->second + 1;
    data.bd_addr = peer_address;
    data.streams_info.stream_type.type = CONTENT_TYPE_MEDIA;
    data.streams_info.reconf_type = bluetooth::bap::ucast::StreamReconfigType::CODEC_CONFIG;
    data.streams_info.stream_type.direction = ASE_DIRECTION_SINK;
    data.streams_info.codec_qos_config_pair.push_back(codec_qos_cfg);
    select_best_codec_config(peer_address, MEDIA_CONTEXT, GMAP, &codec_qos_cfg.codec_config);
    //select_best_qos_config();
    peer->set_peer_media_qos_config(codec_qos_cfg.qos_config);
  }
  btif_transfer_context(btif_cap_handle_evt, BTIF_CAP_RECONFIG_REQ_EVT, (char*)&data,
                        sizeof(tBTIF_CAP_RECONFIG), NULL);
  return true;
}

static bt_status_t change_codec_config_cap_initiator(const RawAddress& peer_address,
                                                     char* msg) {
  BTIF_TRACE_DEBUG("%s: codec change string: %s", __func__, msg);
  change_context_type(peer_address, CONTENT_TYPE_MEDIA);
  if (!btif_cap_initiator.Enabled()) {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator is not enabled";
    return BT_STATUS_NOT_READY;
  }

  if (peer_address.IsEmpty()) {
    LOG(WARNING) << __func__ << ": BTIF CAP Initiator, peer empty";
    return BT_STATUS_PARM_INVALID;
  }
  BtifCapPeer* peer = btif_cap_initiator.FindPeer(peer_address);

  CodecQosConfig codec_qos_cfg;
  CodecConfig cfg = current_media_config;
  if (!strcmp(msg, "48_1")) {
    cfg.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
    UpdateFrameDuration(&cfg, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_7_5));
    UpdateOctsPerFrame(&cfg, 75);
  } else if (!strcmp(msg, "48_2")) {
    cfg.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
    UpdateFrameDuration(&cfg, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10));
    UpdateOctsPerFrame(&cfg, 100);
  } else if (!strcmp(msg, "48_3")) {
    cfg.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
    UpdateFrameDuration(&cfg, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_7_5));
    UpdateOctsPerFrame(&cfg, 90);
  } else if (!strcmp(msg, "48_4")) {
    cfg.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
    UpdateFrameDuration(&cfg, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10));
    UpdateOctsPerFrame(&cfg, 120);
  } else if (!strcmp(msg, "48_5")) {
    cfg.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
    UpdateFrameDuration(&cfg, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_7_5));
    UpdateOctsPerFrame(&cfg, 117);
  } else if (!strcmp(msg, "48_6")) {
    cfg.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
    UpdateFrameDuration(&cfg, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10));
    UpdateOctsPerFrame(&cfg, 155);
  } else {
    BTIF_TRACE_DEBUG("%s: no match for codec", __func__);
    return BT_STATUS_FAIL;
  }
  print_codec_parameters(cfg);
  peer->set_peer_media_codec_config(cfg);
  codec_qos_cfg.codec_config = cfg;
  codec_qos_cfg.qos_config = peer->get_peer_media_qos_config();
  tBTIF_CAP_RECONFIG data;
  data.bd_addr = peer_address;
  data.streams_info.stream_type.type = CONTENT_TYPE_MEDIA;
  data.streams_info.reconf_type = bluetooth::bap::ucast::StreamReconfigType::CODEC_CONFIG;
  data.streams_info.stream_type.direction = ASE_DIRECTION_SINK;
  data.streams_info.codec_qos_config_pair.push_back(codec_qos_cfg);
  btif_transfer_context(btif_cap_handle_evt, BTIF_CAP_RECONFIG_REQ_EVT, (char*)&data,
                        sizeof(tBTIF_CAP_RECONFIG), NULL);
  return BT_STATUS_SUCCESS;
}

static void cleanup_cap_initiator(void) {
  BTIF_TRACE_EVENT("%s", __func__);
  do_in_bta_thread(FROM_HERE, Bind(&BtifCapInitiator::Cleanup,
                                   base::Unretained(&btif_cap_initiator)));
}

static const btcap_initiator_interface_t bt_cap_initiator_interface = {
    sizeof(btcap_initiator_interface_t),
    init_cap_initiator,
    connect_cap_initiator,
    disconnect_cap_initiator,
    set_active_cap_initiator,
    start_stream_cap_initiator,
    stop_stream_cap_initiator,
    codec_config_cap_initiator,
    change_codec_config_cap_initiator,
    cleanup_cap_initiator,
};

RawAddress btif_cap_initiator_music_active_peer(void) {
  return btif_cap_initiator.MusicActivePeer();
}

RawAddress btif_cap_initiator_voice_active_peer(void) {
  return btif_cap_initiator.VoiceActivePeer();
}

bool btif_cap_request_csip_lock(uint8_t setId) {
  LOG_INFO(LOG_TAG, "%s", __func__);
  tBTA_CSIP_CSET cset_info; // need to do memset ?
  memset(&cset_info, 0, sizeof(tBTA_CSIP_CSET));
  cset_info = BTA_CsipGetCoordinatedSet(setId);
  /*if (cset_info.p_srvc_uuid != CAP_UUID) {
    return false;
  }*/
  if (cset_info.size > cset_info.total_discovered) {
    LOG_INFO(LOG_TAG, "%s not complete set discovered yet. size = %d discovered = %d",
                    __func__, cset_info.size, cset_info.total_discovered);
  }
  if (setId == cset_info.set_id) {
    LOG_INFO(LOG_TAG, "%s correct set id", __func__);
  } else {
    return false;
  }

  btif_cap_check_and_cancel_lock_release_timer(setId);

  //Aquire lock for entire group.
  tBTA_SET_LOCK_PARAMS lock_params; //need to do memset ?
  lock_params.app_id = btif_cap_initiator.GetCsipAppId();
  lock_params.set_id = cset_info.set_id;
  lock_params.lock_value = LOCK_VALUE;//For lock
  lock_params.members_addr = cset_info.set_members;
  BTA_CsipSetLockValue (lock_params);
  btif_cap_initiator.SetLockFlags(BtifCapInitiator::kFlagStatusPendingLock);
  btif_cap_initiator.SetOrUpdateGroupLockStatus(cset_info.set_id,
                     btif_cap_initiator.CheckLockFlags(BtifCapInitiator::kFlagStatusPendingLock));
  return true;
}

bool btif_cap_request_csip_unlock(uint8_t setId) {
  tBTA_CSIP_CSET cset_info; // need to do memset ?
  memset(&cset_info, 0, sizeof(tBTA_CSIP_CSET));
  cset_info = BTA_CsipGetCoordinatedSet(setId);
  /*if (cset_info.p_srvc_uuid != Uuid::FromString("2B86")) {
    return false;
  }*/
  if (cset_info.size > cset_info.total_discovered) {
    LOG_INFO(LOG_TAG, "%s not complete set discovered yet. size = %d discovered = %d",
                    __func__, cset_info.size, cset_info.total_discovered);
  }
  if (setId == cset_info.set_id) {
    LOG_INFO(LOG_TAG, "%s correct app id", __func__);
  } else {
    return false;
  }
  //Aquire lock for entire group.
  tBTA_SET_LOCK_PARAMS lock_params; //need to do memset ?
  lock_params.app_id = btif_cap_initiator.GetCsipAppId();
  lock_params.set_id = cset_info.set_id;
  lock_params.lock_value = UNLOCK_VALUE;//For Unlock
  lock_params.members_addr = cset_info.set_members;
  BTA_CsipSetLockValue (lock_params);
  btif_cap_initiator.SetLockFlags(BtifCapInitiator::kFlagStatusPendingUnlock);
  btif_cap_initiator.SetOrUpdateGroupLockStatus(cset_info.set_id,
                btif_cap_initiator.CheckLockFlags(BtifCapInitiator::kFlagStatusPendingUnlock));
  return true;
}

void btif_cap_stream_start(void) {
  LOG_INFO(LOG_TAG, "%s", __func__);
  if (!btif_cap_initiator.Enabled())
    return;
  bool ret = false;
  if (false/*btif_cap_initiator.IsCsipRegistered() && (btif_cap_initiator.MusicActiveCSetId() != INVALID_SET_ID)*/) {
    ret = btif_cap_request_csip_lock(btif_cap_initiator.MusicActiveCSetId());
    if (ret == false) {
      tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
      if (pending_cmd == A2DP_CTRL_CMD_STOP ||
         pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
        btif_cap_source_on_suspended(A2DP_CTRL_ACK_FAILURE);
      } else if (pending_cmd == A2DP_CTRL_CMD_START) {
        btif_cap_on_started(A2DP_CTRL_ACK_FAILURE);
      } else {
        BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
      }
      return;
    }
    //call below in lock changed success CB
    //should be dispatched to list of peers in active music group.
    btif_cap_check_and_start_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
  } else {
    int id = btif_cap_initiator.MusicActiveCSetId();
    tBTA_CSIP_CSET cset_info; // need to do memset ?
    memset(&cset_info, 0, sizeof(tBTA_CSIP_CSET));
    cset_info = BTA_CsipGetCoordinatedSet(id);
    std::vector<RawAddress>::iterator itr;
    BTIF_TRACE_DEBUG("%s: size of set members %d", __func__, (cset_info.set_members).size());
    if ((cset_info.set_members).size() > 0) {
      for (itr =(cset_info.set_members).begin(); itr != (cset_info.set_members).end(); itr++) {
         BTIF_TRACE_DEBUG("%s: Sending start request ", __func__);
         BtifCapPeer* p = btif_cap_initiator.FindPeer(*itr);
         if (p->IsConnected())
           btif_cap_initiator_dispatch_sm_event(*itr, BTIF_CAP_START_STREAM_REQ_EVT);
      }
    }
    btif_cap_check_and_start_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
  }
}

#if 0
void cap_do_suspend_in_main_thread(btif_cap_sm_event_t event) {
  if (event != BTIF_CAP_SUSPEND_STREAM_REQ_EVT &&
      event != BTIF_CAP_STOP_STREAM_REQ_EVT)
    return;
  auto cap_do_stream_suspend = [](btif_cap_sm_event_t event) {
    bool is_idle = true;
    for (auto it : btif_cap_initiator.Peers()) {
      const BtifCapPeer* peer = it.second;
      if (peer->StateMachine().StateId() == BtifCapStateMachine::kStateStarted) {
        btif_cap_initiator_dispatch_sm_event(peer->PeerAddress(), event);
        is_idle = false;
      }
    }
    if (is_idle) {
      btif_cap_on_stopped(nullptr);
    }
  };
  // switch to main thread to prevent a race condition of accessing peers
  do_in_main_thread(FROM_HERE, base::Bind(cap_do_stream_suspend, event));
}
#endif

void btif_cap_stream_stop(void) {
  LOG_INFO(LOG_TAG, "%s ", __func__);
  bool ret = false;
  if (false /*btif_cap_initiator.IsCsipRegistered() && (btif_cap_initiator.MusicActiveCSetId() != INVALID_SET_ID)*/) {
    ret = btif_cap_request_csip_lock(btif_cap_initiator.MusicActiveCSetId());
    if (ret == false) {
      tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
      if (pending_cmd == A2DP_CTRL_CMD_STOP ||
         pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
        btif_cap_source_on_suspended(A2DP_CTRL_ACK_FAILURE);
      } else if (pending_cmd == A2DP_CTRL_CMD_START) {
        btif_cap_on_started(A2DP_CTRL_ACK_FAILURE);
      } else {
        BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
      }
      return;
    }
    btif_cap_check_and_start_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
  } else {
    //call below since no CSIP
    btif_cap_initiator_dispatch_sm_event(btif_cap_initiator_music_active_peer(),
                                         BTIF_CAP_STOP_STREAM_REQ_EVT);
  }
}

void btif_cap_stream_suspend(void) {
  LOG_INFO(LOG_TAG, "%s", __func__);
  if (!btif_cap_initiator.Enabled())
    return;
  bool ret = false;
  if (false /*btif_cap_initiator.IsCsipRegistered() && (btif_cap_initiator.MusicActiveCSetId() != INVALID_SET_ID)*/) {
    ret = btif_cap_request_csip_lock(btif_cap_initiator.MusicActiveCSetId());
    //call below in lock changed success CB.
    //should be dispatched to list of peers in active music group.
    if (ret == false) {
      tA2DP_CTRL_CMD pending_cmd = btif_ahim_get_pending_command();
      if (pending_cmd == A2DP_CTRL_CMD_STOP ||
         pending_cmd == A2DP_CTRL_CMD_SUSPEND) {
        btif_cap_source_on_suspended(A2DP_CTRL_ACK_FAILURE);
      } else if (pending_cmd == A2DP_CTRL_CMD_START) {
        btif_cap_on_started(A2DP_CTRL_ACK_FAILURE);
      } else {
        BTIF_TRACE_DEBUG("%s: no pending command to ack mm audio", __func__);
      }
      return;
    }
    btif_cap_check_and_start_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
  } else {
    int id = btif_cap_initiator.MusicActiveCSetId();
    tBTA_CSIP_CSET cset_info; // need to do memset ?
    memset(&cset_info, 0, sizeof(tBTA_CSIP_CSET));
    cset_info = BTA_CsipGetCoordinatedSet(id);
    std::vector<RawAddress>::iterator itr;
    BTIF_TRACE_DEBUG("%s: size of set members %d", __func__, (cset_info.set_members).size());
    if ((cset_info.set_members).size() > 0) {
      for (itr =(cset_info.set_members).begin(); itr != (cset_info.set_members).end(); itr++) {
         BTIF_TRACE_DEBUG("%s: Sending suspend request ", __func__);
         BtifCapPeer* p = btif_cap_initiator.FindPeer(*itr);
         if (p->IsConnected())
           btif_cap_initiator_dispatch_sm_event(*itr, BTIF_CAP_SUSPEND_STREAM_REQ_EVT);
      }
    }
    btif_cap_check_and_start_group_procedure_timer(btif_cap_initiator.MusicActiveCSetId());
  }
}


void btif_cap_disconnect(const RawAddress& peer_address, int context_type) {
  LOG_INFO(LOG_TAG, "%s: peer %s", __func__, peer_address.ToString().c_str());
  disconnect_cap_initiator(peer_address, context_type);
}

static void btif_cap_initiator_dispatch_sm_event(const RawAddress& peer_address,
                                             btif_cap_sm_event_t event) {
  BtifCapEvent btif_cap_event(event, nullptr, 0);
  BTIF_TRACE_EVENT("%s: peer_address=%s event=%s", __func__,
                   peer_address.ToString().c_str(),
                   btif_cap_event.ToString().c_str());

  btif_transfer_context(btif_cap_handle_evt, event, (char *)&peer_address,
                        sizeof(RawAddress), NULL);
}

bt_status_t btif_cap_initiator_execute_service(bool enable) {
  BTIF_TRACE_EVENT("%s: service: %s", __func__,
                   (enable) ? "enable" : "disable");

  if (enable) {
    BTA_RegisterCsipApp(bta_csip_callback, base::Bind([](uint8_t status, uint8_t app_id) {
                                             if (status != BTA_CSIP_SUCCESS) {
                                                LOG(ERROR) << "Can't register CSIP module ";
                                                return;
                                             }
                                             BTIF_TRACE_DEBUG("App ID: %d", app_id);
                                             btif_cap_initiator.SetCsipAppId(app_id);
                                             btif_cap_initiator.SetCsipRegistration(true);} ));
    return BT_STATUS_SUCCESS;
  }

  // Disable the service
  //BTA_UnregisterCsipApp();
  return BT_STATUS_FAIL;
}

// Get the CAP callback interface for CAP Initiator profile
const btcap_initiator_interface_t* btif_cap_initiator_get_interface(void) {
  BTIF_TRACE_EVENT("%s", __func__);
  return &bt_cap_initiator_interface;
}

bool btif_cap_is_connected(void) {
  BtifCapPeer* peer = btif_cap_initiator_find_music_active_peer();
  if (peer == nullptr) {
    BTIF_TRACE_WARNING("%s: No music active peer found", __func__);
    peer = btif_cap_initiator_find_voice_active_peer();
    if (peer == nullptr) {
      BTIF_TRACE_WARNING("%s: No voice active peer found", __func__);
      return false;
    }
  }

  bool connected = peer->IsConnected();
  BTIF_TRACE_DEBUG("%s: Peer %s is %s", __func__,
                   peer->PeerAddress().ToString().c_str(),
                   (connected) ? "connected" : "not connected");
  return connected;
}

void btif_cap_clear_remote_suspend_flag(void) {
  BtifCapPeer* peer = btif_cap_initiator_find_music_active_peer();
  if (peer == nullptr) {
    BTIF_TRACE_WARNING("%s: No music active peer found", __func__);
    return;
  }

  BTIF_TRACE_DEBUG("%s: Peer %s : flags=%s are cleared", __func__,
                   peer->PeerAddress().ToString().c_str(),
                   peer->FlagsToString().c_str());
  peer->ClearFlags(BtifCapPeer::kFlagRemoteSuspend);
}

bool FindPeerByCigId(uint8_t cig_id) {
  for (auto it : cig_id_) {
    if (it.second == cig_id) {
      return true;
    }
  }
  return false;
}

bool SelectCodecConfig(const RawAddress& bd_addr, bool is_codec_changed) {
  BTIF_TRACE_DEBUG("%s: Peer %s ", __func__,
                   bd_addr.ToString().c_str());
  BtifCapPeer* peer = btif_cap_initiator.FindPeer(bd_addr);
  if (peer == nullptr) {
    BTIF_TRACE_WARNING("%s: peer is NULL", __func__);
  }

  uint8_t set_size = 0;
  if (is_codec_changed)
    BTIF_TRACE_DEBUG("%s: config changed from apps", __func__);
  int context_type = peer->GetContextType();
  int profile_type = peer->GetProfileType();
  BTIF_TRACE_DEBUG("%s: context type: %d", __func__, context_type);
  tBTA_CSIP_CSET cset_info; // need to do memset ?
  memset(&cset_info, 0, sizeof(cset_info));
  cset_info = BTA_CsipGetCoordinatedSet(peer->SetId());
  BTIF_TRACE_DEBUG("%s: cset members size: %d", __func__, (uint8_t)(cset_info.size));
  if (cset_info.size == 0) {
    set_size = 1;
  } else {
    set_size = cset_info.size;
  }
  CodecConfig codec_config_;
  CodecQosConfig codec_qos_config;
  QosConfig qos_configs;
  CISConfig cis_config;
  if (context_type == CONTEXT_TYPE_MUSIC) {
    BTIF_TRACE_WARNING("%s: going for best config", __func__);
    memset(&codec_config_, 0, sizeof(codec_config_));
    select_best_codec_config(bd_addr, context_type, profile_type, &codec_config_);
    print_codec_parameters(codec_config_);
    peer->set_peer_media_codec_config(codec_config_);
    codec_qos_config.codec_config = codec_config_;


    BTIF_TRACE_DEBUG("%s: sample rate : %d, frame_durateion: %d, octets: %d, ",
                      __func__, static_cast<uint16_t>(codec_config_.sample_rate),
                      GetFrameDuration(&codec_config_), GetOctsPerFrame(&codec_config_));
    std::vector<QoSConfig> tmap_qos_config = get_qos_params_for_codec(BAP, MEDIA_LL_CONTEXT, codec_config_.sample_rate,
                                                                      GetFrameDuration(&codec_config_), GetOctsPerFrame(&codec_config_));
    BTIF_TRACE_DEBUG("%s: tmap qos size %d", __func__, (uint8_t)tmap_qos_config.size());
    //TODO: fill cig id and cis count from
    //Currently it is a single size vector
    for (uint8_t j = 0; j < (uint8_t)tmap_qos_config.size(); j++) {
      uint32_t sdu_interval = tmap_qos_config[j].sdu_int_micro_secs;
      codec_qos_config.qos_config.cig_config = {
                        .cig_id = peer->SetId(),
                        .cis_count = set_size,
                        .packing = 0x01, // interleaved
                        .framing =  tmap_qos_config[j].framing, // unframed
                        .max_tport_latency_m_to_s =  tmap_qos_config[j].max_trans_lat,
                        .max_tport_latency_s_to_m = tmap_qos_config[j].max_trans_lat,
                        .sdu_interval_m_to_s = {static_cast<uint8_t>(sdu_interval & 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 8)& 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 16)& 0xFF)},
                        .sdu_interval_s_to_m = {static_cast<uint8_t>(sdu_interval & 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 8)& 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 16)& 0xFF)}
                        };
      BTIF_TRACE_DEBUG("%s: framing: %d, transport latency: %d sdu_interval: %d", __func__,
                        tmap_qos_config[j].framing, tmap_qos_config[j].max_trans_lat,
                        tmap_qos_config[j].sdu_int_micro_secs);
      BTIF_TRACE_DEBUG("%s CIG: packing: %d, transport latency m to s: %d transport latency s to m: %d",
                        __func__, codec_qos_config.qos_config.cig_config.packing, 
                        codec_qos_config.qos_config.cig_config.max_tport_latency_m_to_s,
                        codec_qos_config.qos_config.cig_config.max_tport_latency_s_to_m);
      BTIF_TRACE_DEBUG("%s: Filled CIG config ", __func__);
    }

    for (uint8_t i = 0; i < set_size; i++) {
      //Currently it is a single size vector
      for (uint8_t j = 0; j < (uint8_t)tmap_qos_config.size(); j++) {
        //currently we are making peer id as cis id and
        memset(&cis_config, 0, sizeof(cis_config));
        cis_config.cis_id = i;//TODO:
        cis_config.max_sdu_m_to_s = tmap_qos_config[j].max_sdu_size;
        cis_config.max_sdu_s_to_m = 0;
        cis_config.phy_m_to_s = 0x02;//2mbps
        cis_config.phy_s_to_m = 0x02;
        cis_config.rtn_m_to_s = tmap_qos_config[j].retrans_num;
        cis_config.rtn_s_to_m = tmap_qos_config[j].retrans_num;
      }
      codec_qos_config.qos_config.cis_configs.push_back(cis_config);
      BTIF_TRACE_DEBUG("%s: Filled CIS config for %d", __func__, i);
    }

    //making cig id as setId TODO: later if setId is invalid ?
    for (uint8_t j = 0; j < (uint8_t)tmap_qos_config.size(); j++) {
        uint32_t presen_delay = tmap_qos_config[j].presentation_delay;
        codec_qos_config.qos_config.ascs_config = {
                        .cig_id = peer->SetId(),
                        .cis_id = peer->PeerId(),
                        .target_latency = 0x03,//Target higher reliability
                        .bi_directional = false,
                        .presentation_delay = {static_cast<uint8_t>(presen_delay & 0xFF),
                                               static_cast<uint8_t>((presen_delay >> 8)& 0xFF),
                                               static_cast<uint8_t>((presen_delay >> 16)& 0xFF)},
                        .acquisition_delay = {0x00}
                        };
      BTIF_TRACE_DEBUG("%s: presentation delay = %d", __func__, presen_delay);
      BTIF_TRACE_DEBUG("%s: Filled ASCS config", __func__);
    }
    //codec_qos_config.qos_config = qos_configs;
    peer->set_peer_media_qos_config(codec_qos_config.qos_config);
    print_qos_parameters(codec_qos_config.qos_config);
    peer->set_peer_media_codec_qos_config(codec_qos_config);
    if (false) {//fill voice config if GMAP is supported
      memset(&codec_config_, 0, sizeof(codec_config_));
      memset(&codec_qos_config, 0, sizeof(codec_qos_config));
      select_best_codec_config(bd_addr, VOICE_CONTEXT, GMAP, &codec_config_);
      print_codec_parameters(codec_config_);
      peer->set_peer_media_codec_config(codec_config_);
      codec_qos_config.codec_config = codec_config_;

      //Find next available CIG ID to use
      uint8_t CigId;
      for (CigId = kCigIdMin; CigId < kCigIdMax; CigId++) {
        if (!FindPeerByCigId(CigId)) break;
      }
      if (CigId == kCigIdMax) {
        BTIF_TRACE_ERROR(
            "%s: cannot allocate unique CIG ID=%s : ",
            __PRETTY_FUNCTION__, bd_addr.ToString().c_str());
        return kCigIdMax;
      }
      cig_id_.insert(std::make_pair(bd_addr, CigId));

      BTIF_TRACE_DEBUG("%s: sample rate : %d, frame_durateion: %d, octets: %d, ", __func__,
                       static_cast<uint16_t>(codec_config_.sample_rate),
                       GetFrameDuration(&codec_config_), GetOctsPerFrame(&codec_config_));
      std::vector<QoSConfig> tmap_qos_config = get_qos_params_for_codec(GMAP, VOICE_CONTEXT, codec_config_.sample_rate,
                                                                        GetFrameDuration(&codec_config_), GetOctsPerFrame(&codec_config_));
      BTIF_TRACE_DEBUG("%s: tmap qos size %d", __func__, (uint8_t)tmap_qos_config.size());
      //TODO: fill cig id and cis count from
      //Currently it is a single size vector
      for (uint8_t j = 0; j < (uint8_t)tmap_qos_config.size(); j++) {
        uint32_t sdu_interval = tmap_qos_config[j].sdu_int_micro_secs;
        codec_qos_config.qos_config.cig_config = {
                        .cig_id = CigId,
                        .cis_count = set_size,
                        .packing = 0x01, // interleaved
                        .framing =  tmap_qos_config[j].framing, // unframed
                        .max_tport_latency_m_to_s =  tmap_qos_config[j].max_trans_lat,
                        .max_tport_latency_s_to_m = tmap_qos_config[j].max_trans_lat,
                        .sdu_interval_m_to_s = {static_cast<uint8_t>(sdu_interval & 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 8)& 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 16)& 0xFF)},
                        .sdu_interval_s_to_m = {static_cast<uint8_t>(sdu_interval & 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 8)& 0xFF),
                                                static_cast<uint8_t>((sdu_interval >> 16)& 0xFF)}
                        };
        BTIF_TRACE_DEBUG("%s: framing: %d, transport latency: %d sdu_interval: %d", __func__,
                          tmap_qos_config[j].framing, tmap_qos_config[j].max_trans_lat,
                          tmap_qos_config[j].sdu_int_micro_secs);
        BTIF_TRACE_DEBUG("%s CIG: packing: %d, transport latency m to s: %d transport latency s to m: %d",
                          __func__, codec_qos_config.qos_config.cig_config.packing,
                          codec_qos_config.qos_config.cig_config.max_tport_latency_m_to_s,
                          codec_qos_config.qos_config.cig_config.max_tport_latency_s_to_m);
        BTIF_TRACE_DEBUG("%s: Filled CIG config ", __func__);
      }

      for (uint8_t i = 0; i < set_size; i++) {
        //Currently it is a single size vector
        for (uint8_t j = 0; j < (uint8_t)tmap_qos_config.size(); j++) {
          //currently we are making peer id as cis id and
          memset(&cis_config, 0, sizeof(cis_config));
          cis_config.cis_id = i;//TODO:
          cis_config.max_sdu_m_to_s = tmap_qos_config[j].max_sdu_size;
          cis_config.max_sdu_s_to_m = 0;
          cis_config.phy_m_to_s = 0x02;//2mbps
          cis_config.phy_s_to_m = 0x02;
          cis_config.rtn_m_to_s = tmap_qos_config[j].retrans_num;
          cis_config.rtn_s_to_m = tmap_qos_config[j].retrans_num;
        }
        codec_qos_config.qos_config.cis_configs.push_back(cis_config);
        BTIF_TRACE_DEBUG("%s: Filled CIS config for %d", __func__, i);
      }

      //making cig id as setId TODO: later if setId is invalid ?
      for (uint8_t j = 0; j < (uint8_t)tmap_qos_config.size(); j++) {
          uint32_t presen_delay = tmap_qos_config[j].presentation_delay;
          codec_qos_config.qos_config.ascs_config = {
                                .cig_id = CigId,
                                .cis_id = peer->PeerId(),
                                .target_latency = 0x01,
                                .bi_directional = true,
                                .presentation_delay = {static_cast<uint8_t>(presen_delay & 0xFF),
                                                       static_cast<uint8_t>((presen_delay >> 8)& 0xFF),
                                                       static_cast<uint8_t>((presen_delay >> 16)& 0xFF)},
                                .acquisition_delay = {0x00}
                                };
        BTIF_TRACE_DEBUG("%s: presentation delay = %d", __func__, presen_delay);
        BTIF_TRACE_DEBUG("%s: Filled ASCS config", __func__);
      }
      //codec_qos_config.qos_config = qos_configs;
      peer->set_peer_voice_qos_config(codec_qos_config.qos_config);
      print_qos_parameters(codec_qos_config.qos_config);
      peer->set_peer_voice_codec_qos_config(codec_qos_config);
    }
    return true;
  } else {
    return false;
  }
}

/*static bool select_best_sample_rate(uint8_t samp_freq,
                                    CodecConfig *result_config, uint16_t contextType) {
  BTIF_TRACE_DEBUG("%s:", __func__);
  if (contextType == CONTEXT_TYPE_MUSIC) {
    if (samp_freq & static_cast<uint8_t>(CodecSampleRate::CODEC_SAMPLE_RATE_48000)) {
      result_config->sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
      return true;
    }
    if (samp_freq & static_cast<uint8_t>(CodecSampleRate::CODEC_SAMPLE_RATE_44100)) {
      result_config->sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_44100;
      return true;
    }
  } else if (contextType == CONTEXT_TYPE_VOICE) {
    if (samp_freq & static_cast<uint8_t>(CodecSampleRate::CODEC_SAMPLE_RATE_32000)) {
      result_config->sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_32000;
      return true;
    }
    if (samp_freq & static_cast<uint8_t>(CodecSampleRate::CODEC_SAMPLE_RATE_24000)) {
      result_config->sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_24000;
      return true;
    }
    if (samp_freq & static_cast<uint8_t>(CodecSampleRate::CODEC_SAMPLE_RATE_16000)) {
      result_config->sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_16000;
      return true;
    }
    if (samp_freq & static_cast<uint8_t>(CodecSampleRate::CODEC_SAMPLE_RATE_8000)) {
      result_config->sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_8000;
      return true;
    }
  }
  return false;
}*/

static bool select_best_frame_dura(uint8_t frame_dura,
                                   CodecConfig *result_config) {
  BTIF_TRACE_DEBUG("%s:", __func__);
  if (frame_dura & static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10)) {
    BTIF_TRACE_DEBUG("%s: selecting 10us as best frame duration", __func__);
    UpdateFrameDuration(result_config, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10));
    return true;
  }
  if (frame_dura & static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_7_5)) {
    BTIF_TRACE_DEBUG("%s: selecting 7.5us as best frame duration", __func__);
    UpdateFrameDuration(result_config, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_7_5));
    return true;
  }
  /*if (result_config->sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_44100) {
    if (frame_dura & static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10_884)) {
      UpdateFrameDuration(&result_config, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10_884));
      return true;
    }
    if (frame_dura & static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_8_163)) {
      UpdateFrameDuration(&result_config, static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_8_163));
      return true;
    }
  }*/
  return true;
}

void select_best_codec_config(const RawAddress& bd_addr, uint16_t context_type,
                              uint8_t profile_type, CodecConfig *codec_config) {
    BTIF_TRACE_DEBUG("%s: selected best codec config for context type: %d, profile type%d ",
                        __func__, context_type, profile_type);

    CodecConfig result_codec_config;
    uint8_t tmap_samp_freq = 0;
    uint8_t tmap_fram_dur = 0;
    uint32_t tmap_octets_per_frame = 0;
    std::vector<CodecConfig> pac_record;
    std::vector<CodecConfig> local_codec_config;
    if (btif_bap_get_records(bd_addr, REC_TYPE_CAPABILITY,
                             CONTENT_TYPE_MEDIA | CONTENT_TYPE_UNSPECIFIED,
                             CodecDirection::CODEC_DIR_SINK, &pac_record)) {
      BTIF_TRACE_DEBUG("%s: PAC record found, select best codec config", __func__);
      uint8_t peer_samp_freq = 0;
      uint8_t peer_channel_mode = 0;
      uint8_t peer_fram_dur = 0;
      uint16_t peer_min_octets_per_frame = 0;
      uint16_t peer_max_octets_per_frame = 0;
      uint8_t peer_max_sup_lc3_frames = 0;
      uint32_t peer_vendor_meta_data = 0;
      uint16_t peer_preferred_context = 0;

      //currently differentiating based on frequenct later we will do on context type
      for (auto it = pac_record.begin(); it != pac_record.end(); ++it) {
        if (it->codec_type == CodecIndex::CODEC_INDEX_SOURCE_LC3) {
          //performing only for MUSIC context type based on 44.1KHz and 48KHz
          if (it->sample_rate == CodecSampleRate::CODEC_SAMPLE_RATE_48000) {
            BTIF_TRACE_DEBUG("%s: selecting 48KHz from PAC", __func__);
            peer_samp_freq = static_cast<uint8_t>(it->sample_rate);
            peer_channel_mode = static_cast<uint8_t>(it->channel_mode);
            peer_fram_dur = GetCapSupFrameDurations(&(*it));
            peer_min_octets_per_frame = GetCapSupOctsPerFrame(&(*it)) & 0xFFFF;
            peer_max_octets_per_frame = (GetCapSupOctsPerFrame(&(*it)) & 0xFFFF0000) >> 16;
            peer_max_sup_lc3_frames = GetCapMaxSupLc3Frames(&(*it));
            peer_vendor_meta_data = GetCapVendorMetaData(&(*it));
            peer_preferred_context = GetCapPreferredContexts(&(*it));
            break;
          } else if (it->sample_rate == CodecSampleRate::CODEC_SAMPLE_RATE_44100) {
            BTIF_TRACE_DEBUG("%s: selecting 44.1KHz from PAC", __func__);
            peer_samp_freq = static_cast<uint8_t>(it->sample_rate);
            peer_channel_mode = static_cast<uint8_t>(it->channel_mode);
            peer_fram_dur = GetCapSupFrameDurations(&(*it));
            peer_min_octets_per_frame = GetCapSupOctsPerFrame(&(*it)) & 0xFFFF;
            peer_max_octets_per_frame = (GetCapSupOctsPerFrame(&(*it)) & 0xFFFF0000) >> 16;
            peer_max_sup_lc3_frames = GetCapMaxSupLc3Frames(&(*it));
            peer_vendor_meta_data = GetCapVendorMetaData(&(*it));
            peer_preferred_context = GetCapPreferredContexts(&(*it));
            break;
          }
        }
      }

      BTIF_TRACE_DEBUG("%s: PAC parameters, sample_freq=%d, channel_mode=%d, frame_dura=%d", __func__,
                        peer_samp_freq, peer_channel_mode, peer_fram_dur);
      BTIF_TRACE_DEBUG("%s: PAC parameters, min_octets_per_frame=%d, max_octets_per_frame=%d, peer_max_sup_lc3_frames=%d", __func__,
                        peer_min_octets_per_frame, peer_max_octets_per_frame, peer_max_sup_lc3_frames);
      BTIF_TRACE_DEBUG("%s: PAC parameters, peer_vendor_meta_data=%d, peer_preferred_context=%d", __func__,
                        peer_vendor_meta_data, peer_preferred_context);

      local_codec_config = get_all_codec_configs(BAP, MEDIA_CONTEXT);
      BTIF_TRACE_DEBUG("%s: tmap codec size %d", __func__, (uint8_t)local_codec_config.size());
      for (auto it = local_codec_config.begin(); it != local_codec_config.end(); ++it) {
        if (it->codec_type == CodecIndex::CODEC_INDEX_SOURCE_LC3) {
          if (it->sample_rate == CodecSampleRate::CODEC_SAMPLE_RATE_48000) {
            BTIF_TRACE_DEBUG("%s: selecting 48KHz from TMAP", __func__);
            tmap_samp_freq = static_cast<uint8_t>(it->sample_rate);
            tmap_fram_dur |= GetFrameDuration(&(*it));
            if (tmap_octets_per_frame < GetOctsPerFrame(&(*it)))
              tmap_octets_per_frame = GetOctsPerFrame(&(*it));
          } else if (it->sample_rate == CodecSampleRate::CODEC_SAMPLE_RATE_44100) {
            BTIF_TRACE_DEBUG("%s: selecting 44.1KHz from TMAP", __func__);
            tmap_samp_freq = static_cast<uint8_t>(it->sample_rate);
            tmap_fram_dur |= GetFrameDuration(&(*it));
            if (tmap_octets_per_frame < GetOctsPerFrame(&(*it)))
              tmap_octets_per_frame = GetOctsPerFrame(&(*it));
          }
        }
      }

      BTIF_TRACE_DEBUG("%s: TMAP parameters, sample_freq=%d, frame_duration=%d, octets=%d", __func__,
                        tmap_samp_freq, tmap_fram_dur, tmap_octets_per_frame);
      result_codec_config.codec_type = CodecIndex::CODEC_INDEX_SOURCE_LC3;
      result_codec_config.codec_priority = CodecPriority::CODEC_PRIORITY_DEFAULT;
      result_codec_config.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;//currently we are proceeding with 48K only
      result_codec_config.channel_mode = CodecChannelMode::CODEC_CHANNEL_MODE_MONO;
      //select_best_sample_rate(peer_samp_freq & tmap_samp_freq, &result_codec_config, context_type);
      select_best_frame_dura(peer_fram_dur & tmap_fram_dur, &result_codec_config);

      if (tmap_octets_per_frame < peer_min_octets_per_frame ||
          tmap_octets_per_frame > peer_max_octets_per_frame) {
        BTIF_TRACE_DEBUG("%s: octetes per frame is out of bound: %d ", __func__, tmap_octets_per_frame);
        UpdateOctsPerFrame(&result_codec_config, tmap_octets_per_frame);
      } else {
        BTIF_TRACE_DEBUG("%s: octetes per frame is in limit update 100 octets: %d ", __func__, tmap_octets_per_frame);
        UpdateOctsPerFrame(&result_codec_config, tmap_octets_per_frame);//TODO: make this as peer octets
      }

      UpdateCapVendorMetaData(&result_codec_config, peer_vendor_meta_data);
      UpdateCapMaxSupLc3Frames(&result_codec_config, peer_max_sup_lc3_frames);
      UpdateLc3BlocksPerSdu(&result_codec_config, 1);
      *codec_config = result_codec_config;
    } else {
      BTIF_TRACE_DEBUG("%s: PAC record not found, select mandatory config", __func__);
      mandatory_codec_selected = true;
      std::vector<CodecConfig> codec_pref_config;
      codec_pref_config = get_all_codec_configs(BAP, MEDIA_CONTEXT);
      BTIF_TRACE_DEBUG("%s: tmap codec size %d", __func__, (uint8_t)codec_pref_config.size());
      for (auto it = codec_pref_config.begin(); it != codec_pref_config.end(); ++it) {
        if (it->codec_type == CodecIndex::CODEC_INDEX_SOURCE_LC3) {
          if (it->sample_rate == CodecSampleRate::CODEC_SAMPLE_RATE_48000) {
            BTIF_TRACE_DEBUG("%s: selecting 48KHz from TMAP", __func__);
            result_codec_config.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_48000;
            tmap_fram_dur |= GetFrameDuration(&(*it));
            if (tmap_octets_per_frame < GetOctsPerFrame(&(*it)))
              tmap_octets_per_frame = GetOctsPerFrame(&(*it));
          } else if (it->sample_rate == CodecSampleRate::CODEC_SAMPLE_RATE_44100) {
            BTIF_TRACE_DEBUG("%s: selecting 44.1KHz from TMAP", __func__);
            result_codec_config.sample_rate = CodecSampleRate::CODEC_SAMPLE_RATE_44100;
            tmap_fram_dur |= GetFrameDuration(&(*it));
            if (tmap_octets_per_frame < GetOctsPerFrame(&(*it)))
              tmap_octets_per_frame = GetOctsPerFrame(&(*it));
          }
        }
      }
      BTIF_TRACE_DEBUG("%s: TMAP parameters, frame_duration=%d, octets=%d", __func__, tmap_fram_dur, tmap_octets_per_frame);
      result_codec_config.codec_type = CodecIndex::CODEC_INDEX_SOURCE_LC3;
      result_codec_config.codec_priority = CodecPriority::CODEC_PRIORITY_DEFAULT;
      result_codec_config.channel_mode = CodecChannelMode::CODEC_CHANNEL_MODE_MONO;
      //select_best_sample_rate(peer_samp_freq & tmap_samp_freq, &result_codec_config);
      select_best_frame_dura(tmap_fram_dur, &result_codec_config);
      UpdateOctsPerFrame(&result_codec_config, tmap_octets_per_frame);
      //UpdateCapVendorMetaData(&result_codec_config, peer_vendor_meta_data);
      UpdateLc3BlocksPerSdu(&result_codec_config, 1);;//currently making it for media case
      BTIF_TRACE_DEBUG("%s: saved codec config", __func__);
      *codec_config = result_codec_config;
    }
}

bool btif_cap_is_active() {
    return true;
}

uint16_t btif_cap_get_sample_rate() {
  if (current_media_config.sample_rate != CodecSampleRate::CODEC_SAMPLE_RATE_NONE) {
    BTIF_TRACE_DEBUG("[CAP]:%s: sample_rate = %d",__func__, current_media_config.sample_rate);
    return static_cast<uint16_t>(current_media_config.sample_rate);
  } else {
    BTIF_TRACE_DEBUG("[CAP]:%s: default sample_rate = %d",__func__, default_config.sample_rate);
    return static_cast<uint16_t>(default_config.sample_rate);
  }
}

uint8_t btif_cap_get_ch_mode() {
  if (current_media_config.channel_mode != CodecChannelMode::CODEC_CHANNEL_MODE_NONE) {
    BTIF_TRACE_DEBUG("[CAP]:%s: channel mode = %d",__func__, current_media_config.channel_mode);
    return static_cast<uint8_t>(current_media_config.channel_mode);
  } else {
    BTIF_TRACE_DEBUG("[CAP]:%s: channel mode = %d",__func__, default_config.channel_mode);
    return static_cast<uint8_t>(default_config.channel_mode);
  }
}

uint32_t btif_cap_get_bitrate() {
    //based on bitrate set (100(80kbps), 120 (96kbps), 155 (128kbps))
    uint32_t bitrate = 0;
    switch (static_cast<int>(GetOctsPerFrame(&current_media_config))) {
        case 40:
          bitrate = 32000;
          break;
        case 98:
        case 130:
          bitrate = 95550;
          break;
        case 75:
        case 100:
          bitrate = 80000;
          break;
        case 90:
        case 120:
          bitrate = 96000;
          break;
        case 117:
        case 155:
          bitrate = 124000;
          break;
        default:
          bitrate = 124000;
          break;
    }
    BTIF_TRACE_DEBUG("[CAP]%s: bitrate = %d",__func__,bitrate);
    return bitrate;
}

uint32_t btif_cap_get_octets(uint32_t bit_rate) {
    uint32_t octets = 0;
    //UpdateOctsPerFrame(&current_media_config, 155);
    octets = GetOctsPerFrame(&current_media_config);
    BTIF_TRACE_DEBUG("[CAP]%s: octets = %d",__func__,octets);
    return octets;
}

uint16_t btif_cap_get_framelength() {
  uint16_t frame_duration;
  switch (GetFrameDuration(&current_media_config)) {
      case 0:
        frame_duration = 7500; //7.5msec
        break;
      case 1:
        frame_duration = 10000; //10msec
        break;
      default:
        frame_duration = 10000;
  }
  BTIF_TRACE_DEBUG("[CAP]%s: frame duration = %d",__func__,frame_duration);
  return frame_duration;
}

uint8_t btif_cap_get_ch_count() {//update channel mode based on device connection
    uint8_t ch_mode = 0;
    if (current_media_config.channel_mode == CodecChannelMode::CODEC_CHANNEL_MODE_STEREO) {
      ch_mode = 0x02;
    } else if (current_media_config.channel_mode == CodecChannelMode::CODEC_CHANNEL_MODE_MONO) {
      ch_mode = 0x01;
    }
    BTIF_TRACE_DEBUG("[CAP]%s: channel count = %d",__func__,ch_mode);
    return ch_mode;
}

static void btif_debug_cap_peer_dump(int fd, const BtifCapPeer& peer) {
  std::string state_str;
  int state = peer.StateMachine().StateId();
  switch (state) {
    case BtifCapStateMachine::kStateIdle:
      state_str = "Idle";
      break;
    case BtifCapStateMachine::kStateOpening:
      state_str = "Opening";
      break;
    case BtifCapStateMachine::kStateOpened:
      state_str = "Opened";
      break;
    case BtifCapStateMachine::kStateStarted:
      state_str = "Started";
      break;
    case BtifCapStateMachine::kStateReconfiguring:
      state_str = "Reconfiguring";
      break;
    case BtifCapStateMachine::kStateClosing:
      state_str = "Closing";
      break;
    default:
      state_str = "Unknown(" + std::to_string(state) + ")";
      break;
  }

  dprintf(fd, "  Peer: %s\n", peer.PeerAddress().ToString().c_str());
  dprintf(fd, "    Connected: %s\n", peer.IsConnected() ? "true" : "false");
  dprintf(fd, "    Streaming: %s\n", peer.IsStreaming() ? "true" : "false");
  dprintf(fd, "    State Machine: %s\n", state_str.c_str());
  dprintf(fd, "    Flags: %s\n", peer.FlagsToString().c_str());
  dprintf(fd, "    Peer ID: %d\n", peer.PeerId());

}

void print_codec_parameters(CodecConfig config) {
  uint8_t frame = GetFrameDuration(&config);
  uint8_t lc3blockspersdu = GetLc3BlocksPerSdu(&config);
  uint16_t octets = GetOctsPerFrame(&config);
  uint32_t vendormetadata = GetCapVendorMetaData(&config);
  LOG_DEBUG(
    LOG_TAG,
    "codec_type=%d codec_priority=%d "
    "sample_rate=0x%x bits_per_sample=0x%x "
    "channel_mode=0x%x",
    config.codec_type, config.codec_priority,
    config.sample_rate, config.bits_per_sample,
    config.channel_mode);
  LOG_DEBUG(
    LOG_TAG,
    "frame_duration=%d lc3_blocks_per_SDU=%d "
    "octets_per_frame=%d vendor_meta_data=%d ",
    frame, lc3blockspersdu,
    octets, vendormetadata);
}

void print_qos_parameters(QosConfig qos) {
    LOG_DEBUG(
    LOG_TAG,
    "CIG --> cig_id=%d cis_count=%d "
    "packing=%d framing=%d "
    "max_tport_latency_m_to_s=%d "
    "max_tport_latency_s_to_m=%d "
    "sdu_interval_m_to_s[0] = %x "
    "sdu_interval_m_to_s[1] = %x "
    "sdu_interval_m_to_s[2] = %x ",
    qos.cig_config.cig_id, qos.cig_config.cis_count,
    qos.cig_config.packing, qos.cig_config.framing,
    qos.cig_config.max_tport_latency_m_to_s,
    qos.cig_config.max_tport_latency_s_to_m,
    qos.cig_config.sdu_interval_m_to_s[0],
    qos.cig_config.sdu_interval_m_to_s[1],
    qos.cig_config.sdu_interval_m_to_s[2]);
    for (auto it = qos.cis_configs.begin(); it != qos.cis_configs.end(); ++it) {
      LOG_DEBUG(
      LOG_TAG,
      "CIS --> cis_id = %d max_sdu_m_to_s = %d "
      "max_sdu_s_to_m=%d "
      "phy_m_to_s = %d "
      "phy_s_to_m = %d "
      "rtn_m_to_s = %d "
      "rtn_s_to_m = %d",
      it->cis_id, it->max_sdu_m_to_s,
      it->max_sdu_s_to_m,
      it->phy_m_to_s, it->phy_s_to_m,
      it->rtn_m_to_s, it->rtn_s_to_m);
    }
    LOG_DEBUG(
      LOG_TAG,
      "ASCS --> cig_id = %d cis_id = %d "
      "target_latency=%d "
      "bi_directional = %d "
      "presentation_delay[0] = %x "
      "presentation_delay[1] = %x "
      "presentation_delay[2] = %x ",
      qos.ascs_config.cig_id,
      qos.ascs_config.cis_id,
      qos.ascs_config.target_latency,
      qos.ascs_config.bi_directional,
      qos.ascs_config.presentation_delay[0],
      qos.ascs_config.presentation_delay[1],
      qos.ascs_config.presentation_delay[2]);
}

static void btif_debug_cap_initiator_dump(int fd) {
  bool enabled = btif_cap_initiator.Enabled();

  dprintf(fd, "\nA2DP Source State: %s\n", (enabled) ? "Enabled" : "Disabled");
  if (!enabled) return;
  //dprintf(fd, "  Active peer: %s\n",
    //      btif_cap_initiator.ActivePeer().ToString().c_str());
  for (auto it : btif_cap_initiator.Peers()) {
    const BtifCapPeer* peer = it.second;
    btif_debug_cap_peer_dump(fd, *peer);
  }
}

void btif_debug_cap_dump(int fd) {
  btif_debug_cap_initiator_dump(fd);
}
