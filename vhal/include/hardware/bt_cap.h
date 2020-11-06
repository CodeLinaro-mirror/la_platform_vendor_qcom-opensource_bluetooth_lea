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

#ifndef ANDROID_INCLUDE_BT_CAP_H
#define ANDROID_INCLUDE_BT_CAP_H

#include <vector>

#include <hardware/bluetooth.h>
#include <hardware/bt_av.h>
#include <hardware/bt_pacs_client.h>

__BEGIN_DECLS

#define BT_PROFILE_CAP_ID "bt_cap_proflie"
using bluetooth::bap::pacs::CodecConfig;
/* Bluetooth CAP connection states */
typedef enum {
  BTCAP_CONNECTION_STATE_DISCONNECTED = 0,
  BTCAP_CONNECTION_STATE_CONNECTING,
  BTCAP_CONNECTION_STATE_CONNECTED,
  BTCAP_CONNECTION_STATE_DISCONNECTING
} btcap_connection_state_t;

/* Bluetooth CAP datapath states */
typedef enum {
  BTCAP_AUDIO_STATE_REMOTE_SUSPEND = 0,
  BTCAP_AUDIO_STATE_STOPPED,
  BTCAP_AUDIO_STATE_STARTED,
} btcap_audio_state_t;

/** Callback for connection state change.
 *  state will have one of the values from btcap_connection_state_t
 */
typedef void (*btcap_connection_state_callback)(const RawAddress& bd_addr,
                                                               btcap_connection_state_t state,
                                                               uint16_t contextType);

/** Callback for audiopath state change.
 *  state will have one of the values from btcap_audio_state_t
 */
typedef void (*btcap_audio_state_callback)(const RawAddress& bd_addr,
                                                        btcap_audio_state_t state,
                                                        uint16_t contextType);

/** Callback for audio configuration change.
 *  Used only for the CAP Initiator interface.
 */
typedef void (*btcap_audio_config_callback)(
    const RawAddress& bd_addr, CodecConfig codec_config,
    std::vector<CodecConfig> codecs_local_capabilities,
    std::vector<CodecConfig> codecs_selectable_capabilities,
    uint16_t contextType);

/** BT-CAP Initiator callback structure. */
typedef struct {
  /** set to sizeof(btcap_initiator_callbacks_t) */
  size_t size;
  btcap_connection_state_callback connection_state_cb;
  btcap_audio_state_callback audio_state_cb;
  btcap_audio_config_callback audio_config_cb;
} btcap_initiator_callbacks_t;

/** Represents the standard BT-CAP Initiator interface.
 */
typedef struct {
  /** set to sizeof(btcap_source_interface_t) */
  size_t size;
  /**
   * Register the BtCap callbacks.
   */
  bt_status_t (*init)(
      btcap_initiator_callbacks_t* callbacks, int max_connected_audio_devices,
      const std::vector<CodecConfig>& codec_priorities);

  /** connect to headset */
  bt_status_t (*connect)(const RawAddress& bd_addr, uint16_t context_type,
                         uint16_t profile_type, uint16_t preferred_context);

  /** dis-connect from headset */
  bt_status_t (*disconnect)(const RawAddress& bd_addr, uint16_t context_type);

  /** sets the connected device as active */
  bt_status_t (*set_active_device)(const RawAddress& bd_addr,
                                   uint16_t context_type);

  /** start stream */
  bt_status_t (*start_stream)(const RawAddress& bd_addr, uint16_t context_type);

  /** stop stream */
  bt_status_t (*stop_stream)(const RawAddress& bd_addr, uint16_t context_type);

  /** configure the codecs settings preferences */
  bt_status_t (*config_codec)(
      const RawAddress& bd_addr,
      std::vector<CodecConfig> codec_preferences,
      uint16_t context_type, uint16_t preferred_context);

  /** configure the codec based on ID*/
  bt_status_t (*change_config_codec)(
      const RawAddress& bd_addr,
      char* Id);

  /** Closes the interface. */
  void (*cleanup)(void);

} btcap_initiator_interface_t;

__END_DECLS

#endif /* ANDROID_INCLUDE_BT_AV_H */
