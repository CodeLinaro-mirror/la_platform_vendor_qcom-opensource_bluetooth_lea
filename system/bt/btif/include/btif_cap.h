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

#ifndef BTIF_CAP_H
#define BTIF_CAP_H

#include <vector>

//#include "bta_cap_api.h"
#include "btif_common.h"
#include "bta_bap_uclient_api.h"
#include "bta_pacs_client_api.h"
#include "bta_ascs_client_api.h"

typedef uint8_t tBTA_CAP_HNDL;
typedef uint8_t tBTIF_CAP_STATUS;

#define BTA_CAP_MAX_EVT 26
#define BTA_CAP_NUM_STRS 6
#define CONTEXT_TYPE_UNKNOWN 0
#define CONTEXT_TYPE_MUSIC 1
#define CONTEXT_TYPE_VOICE 2
#define CONTEXT_TYPE_MUSIC_VOICE 3

#define BTA_CAP_DISCONNECT_EVT 0
#define BTA_CAP_CONNECT_EVT 1
#define BTA_CAP_START_EVT 2
#define BTA_CAP_STOP_EVT 3
#define BTA_CAP_RECONFIG_EVT 4
#define BTA_CAP_CONFIG_EVT 5

#define BTA_CAP_INITIATOR_SERVICE_ID 0xFF
#define CAP_UUID 0xFFFF
#define CAP_TSEP_SNK 1

using bluetooth::bap::ucast::StreamStateInfo;
using bluetooth::bap::ucast::StreamConfigInfo;

using bluetooth::bap::ucast::StreamConnect;
using bluetooth::bap::ucast::StreamType;
using bluetooth::bap::ucast::StreamReconfig;
using bluetooth::bap::ucast::StreamDiscReason;
using bluetooth::bap::ucast::StreamState;
using bluetooth::bap::ucast::QosConfig;

using bluetooth::bap::pacs::CodecConfig;

typedef struct {
  RawAddress bd_addr;
  int contextType;
  int profileType;
}tBTIF_CAP_CONN_DISC;

typedef struct {
  RawAddress bd_addr;
  StreamType stream_type;
  CodecConfig codec_config;
  uint32_t audio_location;
  QosConfig qos_config;
  std::vector<CodecConfig> codecs_selectable;
}tBTA_CAP_CONFIG_INFO;

typedef struct {
  RawAddress bd_addr;
  StreamType stream_type;
  StreamState stream_state;
  StreamDiscReason reason;
}tBTA_CAP_STATE_INFO;

typedef struct {
  RawAddress bd_addr;
  bool is_direct;
  StreamStateInfo streams_info;
}tBTIF_CAP_CONNECT;

typedef struct {
  RawAddress bd_addr;
  StreamStateInfo streams_info;
}tBTIF_CAP_DISCONNECT;

typedef struct {
  RawAddress bd_addr;
  StreamStateInfo streams_info;
}tBTIF_CAP_START;

typedef struct {
  RawAddress bd_addr;
  StreamStateInfo streams_info;
}tBTIF_CAP_STOP;

typedef struct {
  RawAddress bd_addr;
  StreamReconfig streams_info;
}tBTIF_CAP_RECONFIG;

typedef union {
  tBTIF_CAP_CONN_DISC cap_conn_disc;
  tBTA_CAP_STATE_INFO state_info;
  tBTA_CAP_CONFIG_INFO config_info;
  tBTIF_CAP_CONNECT cap_connect;
  tBTIF_CAP_DISCONNECT cap_disconnect;
  tBTIF_CAP_START cap_start;
  tBTIF_CAP_STOP cap_stop;
  tBTIF_CAP_RECONFIG cap_reconfig;
}tBTIF_CAP;

typedef enum {
  /* Reuse BTA_CAP_XXX_EVT - No need to redefine them here */
  BTIF_CAP_CONNECT_REQ_EVT = BTA_CAP_MAX_EVT,
  BTIF_CAP_DISCONNECT_REQ_EVT,
  BTIF_CAP_START_STREAM_REQ_EVT,
  BTIF_CAP_STOP_STREAM_REQ_EVT,
  BTIF_CAP_SUSPEND_STREAM_REQ_EVT,
  BTIF_CAP_RECONFIG_REQ_EVT,
} btif_cap_sm_event_t;

typedef enum {
  BTA_CSIP_NEW_SET_FOUND_EVT = 1,
  BTA_CSIP_SET_MEMBER_FOUND_EVT,
  BTA_CSIP_CONN_STATE_CHG_EVT,
  BTA_CSIP_LOCK_STATUS_CHANGED_EVT,
  BTA_CSIP_LOCK_AVAILABLE_EVT,
  BTA_CSIP_SET_SIZE_CHANGED,
  BTA_CSIP_SET_SIRK_CHANGED,
} btif_csip_sm_event_t;

/**
 * When the local device is CAP source, get the address of the active peer.
 */
RawAddress btif_cap_source_active_peer(void);

/**
 * When the local device is CAP sink, get the address of the active peer.
 */
RawAddress btif_cap_sink_active_peer(void);

/**
 * Start streaming.
 */
void btif_cap_stream_start(void);

/**
 * Stop streaming.
 *
 * @param peer_address the peer address or RawAddress::kEmpty to stop all peers
 */
void btif_cap_stream_stop(void);

/**
 * Suspend streaming.
 */
void btif_cap_stream_suspend(void);

/**
 * Start offload streaming.
 */
void btif_cap_stream_start_offload(void);

/**
 * Check whether ready to start the CAP stream.
 */
bool btif_cap_stream_ready(void);

bool btif_cap_check_if_requested_devices_stopped(void);


/**
 * Check whether the CAP stream is in started state and ready
 * for media start.
 */
bool btif_cap_stream_started_ready(void);

/**
 * Check whether there is a connected peer (either Source or Sink)
 */
bool btif_cap_is_connected(void);

/**
 * Get the Stream Endpoint Type of the Active peer.
 *
 * @return the stream endpoint type: either AVDT_TSEP_SRC or AVDT_TSEP_SNK
 */
uint8_t btif_cap_get_peer_sep(void);

/**
 * Clear the remote suspended flag for the active peer.
 */
void btif_cap_clear_remote_suspend_flag(void);

/**

 * Report CAP Source Codec State for a peer.
 *
 * @param peer_address the address of the peer to report
 * @param codec_config the codec config to report
 * @param codecs_local_capabilities the codecs local capabilities to report
 * @param codecs_selectable_capabilities the codecs selectable capabilities
 * to report
 */
void btif_cap_report_source_codec_state(
    const RawAddress& peer_address,
    const CodecConfig& codec_config,
    const std::vector<CodecConfig>& codecs_local_capabilities,
    const std::vector<CodecConfig>&
        codecs_selectable_capabilities, int contextType);

/**
 * Initialize / shut down the CAP Initiator service.
 *
 * @param enable true to enable the CAP Source service, false to disable it
 * @return BT_STATUS_SUCCESS on success, BT_STATUS_FAIL otherwise
 */
bt_status_t btif_cap_initiator_execute_service(bool enable);

/**
 * Dump debug-related information for the BTIF CAP module.
 *
 * @param fd the file descriptor to use for writing the ASCII formatted
 * information
 */
void btif_debug_cap_dump(int fd);

bool btif_cap_is_active();
uint16_t btif_cap_get_sample_rate();
uint8_t btif_cap_get_ch_mode();
uint32_t btif_cap_get_bitrate();
uint32_t btif_cap_get_octets();
uint16_t btif_cap_get_framelength();
uint8_t btif_cap_get_ch_count();
#endif /* BTIF_CAP_H */
