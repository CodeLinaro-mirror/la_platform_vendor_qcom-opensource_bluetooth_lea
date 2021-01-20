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
#include "ucast_client_int.h"
#include "bt_trace.h"
#include "btif/include/btif_bap_codec_utils.h"
#include "osi/include/properties.h"
#include "uclient_alarm.h"

namespace bluetooth {
namespace bap {
namespace ucast {

using bluetooth::bap::pacs::CodecConfig;
using bluetooth::bap::pacs::ConnectionState;
using bluetooth::bap::pacs::CodecSampleRate;
using bluetooth::bap::pacs::CodecChannelMode;
using bluetooth::bap::pacs::PacsClient;
using bluetooth::bap::cis::CisInterface;
using bluetooth::bap::ascs::AseCodecConfigOp;
using bluetooth::bap::ascs::AseQosConfigOp;
using bluetooth::bap::ascs::AseEnableOp;
using bluetooth::bap::ascs::AseStartReadyOp;
using bluetooth::bap::ascs::AseStopReadyOp;
using bluetooth::bap::ascs::AseDisableOp;
using bluetooth::bap::ascs::AseReleaseOp;
using cis::IsoHciStatus;
using bluetooth::bap::alarm::BapAlarm;

// TODO to change
constexpr uint8_t  LTV_LEN_SAMP_FREQ        = 0X02;
constexpr uint8_t  LTV_TYPE_SAMP_FREQ       = 0X01;


constexpr uint8_t  LTV_VAL_SAMP_FREQ_8K     = 0X01;
constexpr uint8_t  LTV_VAL_SAMP_FREQ_16K    = 0X02;
constexpr uint8_t  LTV_VAL_SAMP_FREQ_24K    = 0X03;
constexpr uint8_t  LTV_VAL_SAMP_FREQ_32K    = 0X04;
constexpr uint8_t  LTV_VAL_SAMP_FREQ_441K   = 0X05;
constexpr uint8_t  LTV_VAL_SAMP_FREQ_48K    = 0X06;

constexpr  uint8_t  LTV_LEN_STRM_AUDIO_CONTEXTS  = 0x03;
constexpr  uint8_t  LTV_TYPE_STRM_AUDIO_CONTEXTS = 0x02;
//constexpr  uint16_t LTV_VAL_CALL_AUDIO_CONTEXT   = 0x0002;

constexpr uint8_t  LTV_LEN_FRAME_DUR        = 0x02;
constexpr uint8_t  LTV_TYPE_FRAME_DUR       = 0x02;
//constexpr uint8_t  LTV_VAL_FRAME_DUR_7_5    = 0x00;
//constexpr uint8_t  LTV_VAL_FRAME_DUR_10     = 0x02;

constexpr uint8_t  LTV_LEN_CHNL_ALLOC       = 0x05;
constexpr uint8_t  LTV_TYPE_CHNL_ALLOC      = 0x03;
constexpr uint32_t LTV_VAL_CHNL_ALLOC_MONO  = 0x00000000;
//constexpr uint32_t LTV_VAL_CHNL_ALLOC_FL    = 0x00000001;
//constexpr uint32_t LTV_VAL_CHNL_ALLOC_FR    = 0x00000002;

constexpr uint8_t  LTV_LEN_OCTS_PER_FRAME   = 0X03;
constexpr uint8_t  LTV_TYPE_OCTS_PER_FRAME  = 0X04;

//default codec ID = 6
constexpr uint8_t  LC3_CODEC_ID          = 0x06;
constexpr uint8_t  OLD_LC3_CODEC_ID_0x01 = 0x01;
constexpr uint8_t  OLD_LC3_CODEC_ID_0x07 = 0x07;

constexpr uint8_t  ASCS_CLIENT_ID        = 0x01;
//constexpr uint8_t  LE_1M_PHY             = 0x01;
constexpr uint8_t  LE_2M_PHY             = 0x02;

//constexpr uint8_t  TGT_LOW_LATENCY       = 0x01;
//constexpr uint8_t  TGT_BAL_LATENCY       = 0x02;
constexpr uint8_t  TGT_HIGH_RELIABLE     = 0x03;

std::map<CodecSampleRate, uint8_t> freq_to_ltv_map = {
   {CodecSampleRate::CODEC_SAMPLE_RATE_8000,  LTV_VAL_SAMP_FREQ_8K   },
   {CodecSampleRate::CODEC_SAMPLE_RATE_16000, LTV_VAL_SAMP_FREQ_16K  },
   {CodecSampleRate::CODEC_SAMPLE_RATE_24000, LTV_VAL_SAMP_FREQ_24K  },
   {CodecSampleRate::CODEC_SAMPLE_RATE_32000, LTV_VAL_SAMP_FREQ_32K  },
   {CodecSampleRate::CODEC_SAMPLE_RATE_44100, LTV_VAL_SAMP_FREQ_441K },
   {CodecSampleRate::CODEC_SAMPLE_RATE_48000, LTV_VAL_SAMP_FREQ_48K  }
};

// common functions used from Stream tracker state Handlers
uint8_t StreamTracker::ChooseBestCodec(StreamType stream_type,
                              std::vector<CodecQosConfig> *codec_qos_configs,
                              PacsDiscovery *pacs_discovery) {
  bool codec_found = false;
  uint8_t index = 0;
  // check the stream direction, based on direction look for
  // matching record from preferred list of upper layer and
  // remote device sink or src pac records
  std::vector<CodecConfig> *pac_records = nullptr;
  if(stream_type.direction == ASE_DIRECTION_SINK) {
    pac_records = &pacs_discovery->sink_pac_records;
  } else if(stream_type.direction == ASE_DIRECTION_SRC) {
    pac_records = &pacs_discovery->src_pac_records;
  }

  for (auto i = codec_qos_configs->begin();
                       i != codec_qos_configs->end();i++) {
    for (auto j = pac_records->begin();
                    j != pac_records->end();j++) {
      CodecConfig *src = &((*i).codec_config);
      CodecConfig *dst = &(*j);
      if(IsCodecConfigEqual(src,dst)) {
        LOG(WARNING) << __func__ << " codec found ";
        codec_found = true;
        break;
      }
    }
    if(codec_found) break;
    else index++;
  }
  if(codec_found) return index;
  else return 0xFF;
}

// fine tuning the QOS params (RTN, MTL, PD) based on
// remote device preferences
bool StreamTracker::ChooseBestQos(QosConfig *src_config,
                                  ascs::AseCodecConfigParams *rem_qos_prefs,
                                  QosConfig *dst_config,
                                  int stream_state) {
  uint8_t final_rtn = 0xFF;
  uint16_t final_mtl = 0xFFFF;
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  std::vector<UcastAudioStream *> streams = audio_strms->FindByCigId(
                                 src_config->ascs_config.cig_id,
                                 stream_state);

  // check if the RTN and MTL is with in the limits
  if(rem_qos_prefs->direction == ASE_DIRECTION_SINK) {
    if(src_config->cis_configs[0].rtn_m_to_s > rem_qos_prefs->pref_rtn) {
      final_rtn = rem_qos_prefs->pref_rtn;
    }
    if(src_config->cig_config.max_tport_latency_m_to_s > rem_qos_prefs->mtl) {
      final_mtl = rem_qos_prefs->mtl;
    }
  } else if(rem_qos_prefs->direction == ASE_DIRECTION_SRC) {
     if(src_config->cis_configs[0].rtn_s_to_m > rem_qos_prefs->pref_rtn) {
      final_rtn = rem_qos_prefs->pref_rtn;
    }
    if(src_config->cig_config.max_tport_latency_s_to_m > rem_qos_prefs->mtl) {
      final_mtl = rem_qos_prefs->mtl;
    }
  }

  // check if PD is within the limits
  if(src_config->ascs_config.presentation_delay < rem_qos_prefs->pd_min) {
    memcpy(&dst_config->ascs_config.presentation_delay, &rem_qos_prefs->pd_min,
            sizeof(dst_config->ascs_config.presentation_delay));
  } else if(src_config->ascs_config.presentation_delay >
                                  rem_qos_prefs->pd_max) {
    memcpy(&dst_config->ascs_config.presentation_delay, &rem_qos_prefs->pd_max,
            sizeof(dst_config->ascs_config.presentation_delay));
  }

  // check if anything to be updated for all streams
  if(final_rtn == 0xFF && final_mtl == 0XFFFF) {
    LOG(WARNING) << __func__  << " No fine tuning for QOS params";
    return true;
  } else if(final_rtn != 0xFF) {
    LOG(WARNING) << __func__  << " updated rtn to " << loghex(final_rtn);
  } else if(final_mtl != 0XFFFF) {
    LOG(WARNING) << __func__  << " updated mtl to " << loghex(final_mtl);
  }

  for (auto i = streams.begin();
                       i != streams.end();i++) {
    UcastAudioStream *stream = (*i);
    if(rem_qos_prefs->direction == ASE_DIRECTION_SINK) {
      if(final_mtl != 0xFFFF) {
        stream->qos_config.cig_config.max_tport_latency_m_to_s = final_mtl;
      }
      if(final_rtn != 0xFF) {
        for (auto it = stream->qos_config.cis_configs.begin();
                          it != stream->qos_config.cis_configs.end(); it++) {
          (*it).rtn_m_to_s = final_rtn;
        }
      }
    } else if(rem_qos_prefs->direction == ASE_DIRECTION_SRC) {
      if(final_mtl != 0xFFFF) {
        stream->qos_config.cig_config.max_tport_latency_s_to_m = final_mtl;
      }
      if(final_rtn != 0xFF) {
        for (auto it = stream->qos_config.cis_configs.begin();
                          it != stream->qos_config.cis_configs.end(); it++) {
          (*it).rtn_s_to_m = final_rtn;
        }
      }
    }
  }
  return true;
}

bool StreamTracker::HandlePacsConnectionEvent(void *p_data) {
  PacsConnectionState *pacs_state =  (PacsConnectionState *) p_data;
  if(pacs_state->state == ConnectionState::CONNECTED) {
    LOG(WARNING) << __func__ << " PACS connected";
  } else if(pacs_state->state == ConnectionState::DISCONNECTED) {
    HandleInternalDisconnect(false);
  }
  return true;
}

bool StreamTracker::HandleAscsConnectionEvent(void *p_data) {
  AscsConnectionState *ascs_state =  (AscsConnectionState *) p_data;
  if(ascs_state->state == GattState::CONNECTED) {
    LOG(WARNING) << __func__ << "ASCS connected";
  } else if(ascs_state->state == GattState::DISCONNECTED) {
    // make all streams ASE state ot idle so that further processing
    // can happen
    UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
    std::vector<UcastAudioStream *> *strms_list = audio_strms->GetAllStreams();

    for (auto it = strms_list->begin(); it != strms_list->end(); it++) {
      (*it)->ase_state = ascs::ASE_STATE_IDLE;
      (*it)->ase_pending_cmd = AscsPendingCmd::NONE;
      (*it)->overall_state = StreamTracker::kStateIdle;
    }
    HandleInternalDisconnect(false);
  }
  return true;
}

bool StreamTracker::ValidateAseUpdate(void* p_data,
                                      IntStrmTrackers *int_strm_trackers,
                                      int exp_strm_state) {
  AscsState *ascs =  ((AscsState *) p_data);

  uint8_t ase_id = ascs->ase_params.ase_id;

  // check if current stream tracker is interested in this ASE update
  if(int_strm_trackers->FindByAseId(ase_id)
                             == nullptr) {
    LOG(WARNING) << __func__  << "Not intended for this tracker";
    return false;
  }

  // find out the stream for the given ase id
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

  UcastAudioStream *stream = audio_strms->FindByAseId(ase_id);


  LOG(WARNING) << __func__  << " stream size " << loghex(audio_strms->size());
  LOG(WARNING) << __func__  << " ase id " << loghex(ase_id);
  LOG(WARNING) << __func__  << " stream " << stream;

  if (stream == nullptr || stream->overall_state != exp_strm_state) {
    LOG(WARNING) << __func__  << "No Audio Stream found";
    return false;
  }

  stream->ase_state = ascs->ase_params.ase_state;
  stream->ase_params = ascs->ase_params;
  stream->ase_pending_cmd = AscsPendingCmd::NONE;
  return true;
}

bool StreamTracker::HandleRemoteDisconnect(uint32_t event,
                                           void* p_data, int cur_state) {
  UpdateControlType(StreamControlType::Disconnect);
  std::vector<StreamType> streams;

  switch(cur_state) {
    case StreamTracker::kStateConnecting: {
      std::vector<StreamConnect> *conn_streams = GetConnStreams();

      for (auto it = conn_streams->begin(); it != conn_streams->end(); it++) {
        StreamType type = it->stream_type;
        streams.push_back(type);
      }
      UpdateStreams(&streams);
    } break;
    case StreamTracker::kStateReconfiguring: {
      std::vector<StreamReconfig> *reconf_streams = GetReconfStreams();

      for (auto it = reconf_streams->begin();
                           it != reconf_streams->end(); it++) {
        StreamType type = it->stream_type;
        streams.push_back(type);
      }
      UpdateStreams(&streams);
    } break;
  }

  // update the state to disconnecting
  TransitionTo(StreamTracker::kStateDisconnecting);
  ProcessEvent(event, p_data);
  return true;
}

bool StreamTracker::HandleInternalDisconnect(bool release) {

  UpdateControlType(StreamControlType::Disconnect);

  std::vector<StreamType> streams;

  int cur_state = StateId();
  LOG(WARNING) << __func__ <<": cur_state: " << cur_state
                           <<", release: " << release;
  switch(cur_state) {
    case StreamTracker::kStateConnecting: {
      std::vector<StreamConnect> *conn_streams = GetConnStreams();

      for (auto it = conn_streams->begin(); it != conn_streams->end(); it++) {
        StreamType type = it->stream_type;
        streams.push_back(type);
      }
      UpdateStreams(&streams);
    } break;
    case StreamTracker::kStateReconfiguring: {
      std::vector<StreamReconfig> *reconf_streams = GetReconfStreams();

      for (auto it = reconf_streams->begin();
                           it != reconf_streams->end(); it++) {
        StreamType type = it->stream_type;
        streams.push_back(type);
      }
      UpdateStreams(&streams);
    } break;
  }

  if (release) {
    StreamContexts *contexts = strm_mgr_->GetStreamContexts();
    AscsClient *ascs_client = strm_mgr_->GetAscsClient();
    UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

    std::vector<AseReleaseOp> ase_ops;
    std::vector<StreamType> *disc_streams = GetStreams();

    for (auto it = disc_streams->begin(); it != disc_streams->end(); it++) {
      StreamContext *context = contexts->FindOrAddByType(*it);

      UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);

      LOG(WARNING) << __func__
                   <<": ase_state: " << loghex(stream->ase_state);
      if (stream && stream->overall_state == cur_state &&
          stream->ase_state != ascs::ASE_STATE_IDLE &&
          stream->ase_state != ascs::ASE_STATE_RELEASING) {
        LOG(WARNING) << __func__  << " going for ASCS release op";
        AseReleaseOp release_op = {
                                    .ase_id = stream->ase_id
                                  };
        ase_ops.push_back(release_op);
        stream->ase_pending_cmd = AscsPendingCmd::RELEASE_ISSUED;
        // change the overall state to starting
        stream->overall_state = StreamTracker::kStateDisconnecting;
      }
    }

    // send consolidated release command to ASCS client
    if(ase_ops.size()) {
      ascs_client->Release(ASCS_CLIENT_ID, strm_mgr_->GetAddress(), ase_ops);
    }
  }
  // update the state to disconnecting
  TransitionTo(StreamTracker::kStateDisconnecting);
  return true;
}

bool StreamTracker::HandleRemoteStop(uint32_t event,
                                           void* p_data, int cur_state) {
  UpdateControlType(StreamControlType::Stop);
  std::vector<StreamType> streams;

  if(cur_state != StreamTracker::kStateStarting ||
     cur_state != StreamTracker::kStateStreaming) {
    return false;
  }
  // update the state to stopping
  TransitionTo(StreamTracker::kStateStopping);
  ProcessEvent(event, p_data);
  return true;
}

bool StreamTracker::HandleRemoteReconfig(uint32_t event,
                                           void* p_data, int cur_state) {
  UpdateControlType(StreamControlType::Stop);
  std::vector<StreamType> streams;

  if(cur_state != StreamTracker::kStateConnected) {
    return false;
  }
  // update the state to Reconfiguring
  TransitionTo(StreamTracker::kStateReconfiguring);
  ProcessEvent(event, p_data);
  return true;
}

void StreamTracker::HandleAseOpFailedEvent(void *p_data) {
  AscsOpFailed *ascs_op =  ((AscsOpFailed *) p_data);
  std::vector<ascs::AseOpStatus> *ase_list = &ascs_op->ase_list;
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

  if(ascs_op->ase_op_id == ascs::AseOpId::CODEC_CONFIG) {
    // treat it like internal failure
    for (auto i = ase_list->begin(); i != ase_list->end();i++) {
      UcastAudioStream *stream = audio_strms->FindByAseId((i)->ase_id);
      if(stream) {
        stream->ase_pending_cmd = AscsPendingCmd::NONE;
        stream->overall_state = StreamTracker::kStateIdle;
      }
    }
    HandleInternalDisconnect(false);
  } else {
    HandleInternalDisconnect(true);
  }
}

void StreamTracker::HandleAseStateEvent(void *p_data,
                                        StreamControlType control_type,
                                        IntStrmTrackers *int_strm_trackers) {
  // check the state and if the state is codec configured for all ASEs
  // then proceed with group creation
  AscsState *ascs =  ((AscsState *) p_data);

  uint8_t ase_id = ascs->ase_params.ase_id;

  // check if current stream tracker is interested in this ASE update
  if(int_strm_trackers->FindByAseId(ase_id) == nullptr) {
    LOG(WARNING) << __func__ << ": Not intended for this tracker";
    return;
  }

  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

  UcastAudioStream *stream = audio_strms->FindByAseId(ase_id);

  if(stream == nullptr) {
    return;
  } else {
    stream->ase_state = ascs->ase_params.ase_state;
    stream->ase_params = ascs->ase_params;
    stream->ase_pending_cmd = AscsPendingCmd::NONE;
  }

  if(ascs->ase_params.ase_state == ascs::ASE_STATE_CODEC_CONFIGURED) {
    stream->pref_qos_params = ascs->ase_params.codec_config_params;
    // find out the stream for the given ase id

    LOG(WARNING) << __func__  << ": stream size: " << loghex(audio_strms->size())
                              << ", ase id: " << loghex(ase_id)
                              << ", stream: " << stream;

    // decide on best QOS params by comparing the upper layer prefs
    // and remote dev's preferences
    int state = StreamTracker::kStateIdle;

    if(control_type == StreamControlType::Connect) {
      state = StreamTracker::kStateConnecting;
    } else if(control_type == StreamControlType::Reconfig) {
      state = StreamTracker::kStateReconfiguring;
    }

    ChooseBestQos(&stream->req_qos_config,
                  &ascs->ase_params.codec_config_params,
                  &stream->qos_config, state);

    // check for all trackers codec is configured or not
    std::vector<IntStrmTracker *> *all_trackers =
                        int_strm_trackers->GetTrackerList();
    uint8_t num_codec_configured = 0;
    for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
      UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
      if(stream->ase_state == ascs::ASE_STATE_CODEC_CONFIGURED) {
        num_codec_configured++;
      }
    }

    if(int_strm_trackers->size() != num_codec_configured) {
      LOG(WARNING) << __func__  << " code not configured for all streams";
      return;
    }

    for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
      UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
      QosConfig *qos_config = &stream->qos_config;

      CisInterface *cis_intf = strm_mgr_->GetCisInterface();
      bool reconfig =
                (control_type == StreamControlType::Reconfig ? true : false);

      IsoHciStatus status =  cis_intf->CreateCig(strm_mgr_->GetAddress(),
                                                 reconfig,
                                                 qos_config->cig_config,
                                                 qos_config->cis_configs);
      if( status == IsoHciStatus::ISO_HCI_SUCCESS) {
        stream->cig_state = CigState::CREATED;
      } else if (status == IsoHciStatus::ISO_HCI_IN_PROGRESS) {
        stream->cis_pending_cmd = CisPendingCmd::CIG_CREATE_ISSUED;
      } else {
        LOG(WARNING) << __func__  << " CIG create Failed";
      }
    }
  } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_QOS_CONFIGURED) {
    // TODO update the state as connected using callbacks
    // make the state transition to connected

    // check for all trackers QOS is configured or not
    // if so update it as streams are connected
    std::vector<IntStrmTracker *> *all_trackers =
                        int_strm_trackers->GetTrackerList();
    uint8_t num_qos_configured = 0;
    for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
      UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
      if(stream->ase_state == ascs::ASE_STATE_QOS_CONFIGURED &&
         stream->cig_state == CigState::CREATED) {
        num_qos_configured++;
      }
    }

    if(int_strm_trackers->size() != num_qos_configured) {
      LOG(WARNING) << __func__  << " QOS not configured for all streams";
      return;
    }

    for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
      UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
      stream->overall_state = kStateConnected;
    }

    // update the state to connected
    TransitionTo(StreamTracker::kStateConnected);

  } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_RELEASING) {
    HandleRemoteDisconnect(ASCS_ASE_STATE_EVT, p_data, StateId());
  }
}

bool StreamTracker::HandleStop(void* p_data, int cur_state) {
  BapStop *evt_data = (BapStop *) p_data;

  UpdateControlType(StreamControlType::Stop);

  UpdateStreams(&evt_data->streams);

  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  AscsClient *ascs_client = strm_mgr_->GetAscsClient();
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

  std::vector<AseDisableOp> ase_ops;
  std::vector<StreamType> *stop_streams = GetStreams();

  for (auto it = stop_streams->begin();
                       it != stop_streams->end(); it++) {
    StreamContext *context = contexts->FindOrAddByType(*it);
    LOG(WARNING) << __func__  << " going for ASCS disable op";
    AseDisableOp disable_op = {
                        .ase_id = context->ase_id
    };
    ase_ops.push_back(disable_op);
  }

  // send consolidated disable command to ASCS client
  if(ase_ops.size()) {
    ascs_client->Disable(ASCS_CLIENT_ID, strm_mgr_->GetAddress(), ase_ops);
  }

  for (auto it = stop_streams->begin();
                       it != stop_streams->end(); it++) {
    StreamContext *context = contexts->FindOrAddByType(*it);
    UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
    if (stream != nullptr && stream->overall_state == cur_state) {
      // change the connection state to disable issued
      stream->ase_pending_cmd = AscsPendingCmd::DISABLE_ISSUED;
      // change the overall state to stopping
      stream->overall_state = StreamTracker::kStateStopping;
    }
  }
  TransitionTo(StreamTracker::kStateStopping);
  return true;
}

bool StreamTracker::HandleDisconnect(void* p_data, int cur_state) {
  // expect the disconnection for same set of streams connection
  // has initiated ex: if connect is issued for media (tx), voice(tx & rx)
  // then disconnect is expected for media (tx), voice(tx & rx).
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

  BapDisconnect *evt_data = (BapDisconnect *) p_data;

  UpdateControlType(StreamControlType::Disconnect);

  UpdateStreams(&evt_data->streams);

  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  AscsClient *ascs_client = strm_mgr_->GetAscsClient();

  std::vector<AseReleaseOp> ase_ops;
  std::vector<StreamType> *disc_streams = GetStreams();

  for (auto it = disc_streams->begin(); it != disc_streams->end(); it++) {
    StreamContext *context = contexts->FindOrAddByType(*it);

    UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);

    if(stream && stream->overall_state == cur_state) {
      LOG(WARNING) << __func__  << " going for ASCS release op";
      AseReleaseOp release_op = {
                                  .ase_id = stream->ase_id
                                };
      ase_ops.push_back(release_op);
      stream->ase_pending_cmd = AscsPendingCmd::RELEASE_ISSUED;
      // change the overall state to starting
      stream->overall_state = StreamTracker::kStateDisconnecting;
    }
  }

  // send consolidated release command to ASCS client
  if(ase_ops.size()) {
    ascs_client->Release(ASCS_CLIENT_ID, strm_mgr_->GetAddress(), ase_ops);
  }

  TransitionTo(StreamTracker::kStateDisconnecting);
  return true;
}

void StreamTracker::HandleCigStateEvent(uint32_t event, void *p_data,
                                        IntStrmTrackers *int_strm_trackers) {
  // check if the associated CIG state is created
  // if so go for QOS config operation
  CisGroupState *data = ((CisGroupState *) p_data);

  // check if current stream tracker is interested in this CIG update
  std::vector<IntStrmTracker *> int_trackers =
                        int_strm_trackers->FindByCigId(data->cig_id);
  if(int_trackers.empty()) {
    LOG(WARNING) << __func__  << " Not intended for this tracker";
    return;
  }

  AscsClient *ascs_client = strm_mgr_->GetAscsClient();
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  if(data->state == CigState::CREATED) {
    for (auto i = int_trackers.begin();
                         i != int_trackers.end();i++) {
      UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
      if(stream && stream->cis_pending_cmd ==
                         CisPendingCmd::CIG_CREATE_ISSUED) {
        stream->cis_pending_cmd = CisPendingCmd::NONE;
        stream->cig_state = data->state;
        stream->cis_state = CisState::READY;
      }
    }
  } else if(data->state == CigState::IDLE) {
    // CIG state is idle means there is some failure
    LOG(WARNING) << __func__ << " CIG creation failed";
    HandleInternalDisconnect(false);
    return;
  }

  // check for all trackers CIG is created or not
  // if so proceed with QOS config operaiton
  std::vector<IntStrmTracker *> *all_trackers =
                      int_strm_trackers->GetTrackerList();
  uint8_t num_cig_created = 0;

  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    if(stream && stream->cig_state == CigState::CREATED) {
      num_cig_created++;
    }
  }

  if(int_strm_trackers->size() != num_cig_created) {
    LOG(WARNING) << __func__  << " All CIGs are not created";
    return;
  }

  std::vector<AseQosConfigOp> ase_ops;
  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    QosConfig *qos_config = &((*i)->qos_config);
    LOG(WARNING) << __func__  << "going for ASCS qos config op";
    if(!stream || stream->ase_pending_cmd != AscsPendingCmd::NONE) {
      continue;
    }
    if(stream->direction & cis::DIR_TO_AIR) {

      AseQosConfigOp qos_config_op = {
       .ase_id = (*i)->ase_id,
       .cig_id = qos_config->ascs_config.cig_id,
       .cis_id = qos_config->ascs_config.cis_id,
       .sdu_interval = { qos_config->cig_config.sdu_interval_m_to_s[0],
                         qos_config->cig_config.sdu_interval_m_to_s[1],
                         qos_config->cig_config.sdu_interval_m_to_s[2] },
       .framing = qos_config->cig_config.framing,
       .phy = LE_2M_PHY,
       .max_sdu_size = qos_config->cis_configs[(*i)->cis_id].max_sdu_m_to_s,
       .retrans_number = qos_config->cis_configs[(*i)->cis_id].rtn_m_to_s,
       .trans_latency = qos_config->cig_config.max_tport_latency_m_to_s,
       .present_delay = {qos_config->ascs_config.presentation_delay[0],
                         qos_config->ascs_config.presentation_delay[1],
                         qos_config->ascs_config.presentation_delay[2]}
      };
      ase_ops.push_back(qos_config_op);

    } else if(stream->direction & cis::DIR_FROM_AIR) {
      AseQosConfigOp qos_config_op = {
       .ase_id = (*i)->ase_id,
       .cig_id = qos_config->ascs_config.cig_id,
       .cis_id = qos_config->ascs_config.cis_id,
       .sdu_interval = { qos_config->cig_config.sdu_interval_s_to_m[0],
                         qos_config->cig_config.sdu_interval_s_to_m[1],
                         qos_config->cig_config.sdu_interval_s_to_m[2] },
       .framing = qos_config->cig_config.framing,
       .phy = LE_2M_PHY,
       .max_sdu_size = qos_config->cis_configs[(*i)->cis_id].max_sdu_s_to_m,
       .retrans_number = qos_config->cis_configs[(*i)->cis_id].rtn_s_to_m,
       .trans_latency = qos_config->cig_config.max_tport_latency_s_to_m,
       .present_delay = {qos_config->ascs_config.presentation_delay[0],
                         qos_config->ascs_config.presentation_delay[1],
                         qos_config->ascs_config.presentation_delay[2]}
      };
      ase_ops.push_back(qos_config_op);
    }
  }

  if(ase_ops.size()) {
    ascs_client->QosConfig(ASCS_CLIENT_ID, strm_mgr_->GetAddress(), ase_ops);
  }

  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    if(stream && stream->ase_pending_cmd != AscsPendingCmd::NONE)
      stream->ase_pending_cmd = AscsPendingCmd::QOS_CONFIG_ISSUED;
  }
}

bool StreamTracker::PrepareCodecConfigPayload(
                                 std::vector<AseCodecConfigOp> *ase_ops,
                                 UcastAudioStream *stream) {
  std::vector<uint8_t> codec_params;
  // check for sampling freq
  for (auto it : freq_to_ltv_map) {
    if(stream->codec_config.sample_rate == it.first) {
      uint8_t len = LTV_LEN_SAMP_FREQ;
      uint8_t type = LTV_TYPE_SAMP_FREQ;
      uint8_t rate = it.second;
      codec_params.insert(codec_params.end(), &len, &len + 1);
      codec_params.insert(codec_params.end(), &type, &type + 1);
      codec_params.insert(codec_params.end(), &rate, &rate + 1);
      break;
    }
  }

  // check for frame duraiton fetch 5th byte
  uint8_t frame_duration = GetFrameDuration(&stream->codec_config);
  uint8_t len = LTV_LEN_FRAME_DUR;
  uint8_t type = LTV_TYPE_FRAME_DUR;
  codec_params.insert(codec_params.end(), &len, &len + 1);
  codec_params.insert(codec_params.end(), &type, &type + 1);
  codec_params.insert(codec_params.end(), &frame_duration,
                                          &frame_duration + 1);

  // audio chnl allcation
  if(stream->codec_config.channel_mode ==
                 CodecChannelMode::CODEC_CHANNEL_MODE_MONO) {
    uint8_t len = LTV_LEN_CHNL_ALLOC;
    uint8_t type = LTV_TYPE_CHNL_ALLOC;
    uint32_t value = LTV_VAL_CHNL_ALLOC_MONO;
    codec_params.insert(codec_params.end(), &len, &len + 1);
    codec_params.insert(codec_params.end(), &type, &type + 1);
    codec_params.insert(codec_params.end(), ((uint8_t *)&value),
                           ((uint8_t *)&value) + sizeof(uint32_t));
  }

  len = LTV_LEN_OCTS_PER_FRAME;
  type = LTV_TYPE_OCTS_PER_FRAME;
  uint16_t octs_per_frame = GetOctsPerFrame(&stream->codec_config);
  codec_params.insert(codec_params.end(), &len, &len + 1);
  codec_params.insert(codec_params.end(), &type, &type + 1);
  codec_params.insert(codec_params.end(), ((uint8_t *)&octs_per_frame),
                        ((uint8_t *)&octs_per_frame) + sizeof(uint16_t));

  char lc3_id[PROPERTY_VALUE_MAX] = {};
  uint8_t lc3_codec_id = LC3_CODEC_ID;
  property_get("persist.vendor.btstack.new_lc3_id", lc3_id, "6");
  lc3_codec_id = static_cast<uint8_t>(atoi(lc3_id));
  if (lc3_codec_id != OLD_LC3_CODEC_ID_0x01 &&
      lc3_codec_id != OLD_LC3_CODEC_ID_0x07) {
    lc3_codec_id = LC3_CODEC_ID;
  }

  LOG(WARNING) << __func__ << ": lc3_codec_id: " << loghex(lc3_codec_id);

  LOG(WARNING) << __func__  << ": going for ASCS codec config op";

  AseCodecConfigOp codec_config_op = {
                            .ase_id = stream->ase_id,
                            .direction = stream->direction,
                            .tgt_latency =  TGT_HIGH_RELIABLE,
                            .tgt_phy = LE_2M_PHY,
                            .codec_id = {lc3_codec_id, 0, 0, 0, 0},
                            .codec_params_len =
                                static_cast <uint8_t> (codec_params.size()),
                            .codec_params = codec_params
  };
  ase_ops->push_back(codec_config_op);
  return true;
}

alarm_t* StreamTracker::SetTimer(const char* alarmname,
                  BapTimeout* timeout, TimeoutReason reason, uint64_t ms) {
  LOG(INFO) << __func__;
  alarm_t* timer = nullptr;

  timeout->bd_addr = strm_mgr_->GetAddress();
  timeout->tracker = this;
  timeout->reason = reason;
  timeout->transition_state = StateId();

  BapAlarm* bap_alarm = strm_mgr_->GetBapAlarm();
  if (bap_alarm != nullptr) {
    timer = bap_alarm->Create(alarmname);
    if (timer == nullptr) {
      LOG(ERROR) << __func__ << ": Not able to create alarm";
      return nullptr;
    }
    LOG(INFO) << __func__ << ": starting " << alarmname;
    bap_alarm->Start(timer, ms, timeout);
  }
  return timer;
}

void StreamTracker::ClearTimer(alarm_t* timer, const char* alarmname) {
  BapAlarm* bap_alarm = strm_mgr_->GetBapAlarm();

  if (bap_alarm != nullptr &&
      bap_alarm->IsScheduled(timer)) {
    LOG(INFO) << __func__ << ": clear " << alarmname;
    bap_alarm->Stop(timer);
  }
}

void StreamTracker::OnTimeout(void* data) {
  BapTimeout* timeout = (BapTimeout *)data;
  if (timeout == nullptr) {
    LOG(INFO) << __func__ << ": timeout data null, return ";
    return;
  }

  bool isReleaseNeeded = false;
  int stream_tracker_id = timeout->transition_state;
  LOG(INFO) << __func__ << ": stream_tracker_ID: " << stream_tracker_id
            << ", timeout reason: " << static_cast<int>(timeout->reason);

  if (timeout->reason == TimeoutReason::STATE_TRANSITION) {
    if (stream_tracker_id == StreamTracker::kStateConnecting) {
      StreamContexts *contexts = strm_mgr_->GetStreamContexts();
      std::vector<StreamConnect> *conn_streams = GetConnStreams();
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

      LOG(WARNING) << __func__ << ": audio_strms: " << audio_strms->size()
                               << ", conn_streams: " << conn_streams->size();

      for (auto it = conn_streams->begin(); it != conn_streams->end(); it++) {
        StreamContext *context = contexts->FindOrAddByType(it->stream_type);
        LOG(INFO) << __func__ << ": connection_state: "
                              << static_cast<int>(context->connection_state);

        if(context->connection_state == IntConnectState::ASCS_DISCOVERED) {
          UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);

          LOG(INFO) << __func__ << ": ase_state: " << stream->ase_state;
          if (stream->ase_state != ascs::ASE_STATE_IDLE &&
             stream->ase_state != ascs::ASE_STATE_RELEASING) {
            LOG(WARNING) << __func__
                         << ": ascs state is neither idle nor releasing";
            isReleaseNeeded = true;
            break;
          }
        }
      }
      LOG(INFO) << __func__ << ": isReleaseNeeded: " << isReleaseNeeded;
      HandleInternalDisconnect(isReleaseNeeded);
    } else if (stream_tracker_id != StreamTracker::kStateDisconnecting) {
      //All other transient states
      HandleInternalDisconnect(true);
    }
  }
  LOG(INFO) << __func__ << ": Exit";
}

void StreamTracker::StateIdle::OnEnter() {
  LOG(INFO) << ": StreamTracker State: Idle";
  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  StreamControlType control_type = tracker_.GetControlType();

  if(control_type != StreamControlType::Disconnect &&
     control_type != StreamControlType::Connect) {
    return;
  }

  LOG(WARNING) << __func__
               << ": control_type: " << static_cast<int>(control_type);
  if(control_type == StreamControlType::Disconnect) {
    std::vector<StreamType> *disc_streams = tracker_.GetStreams();
    LOG(WARNING) << __func__ << ": size: " << disc_streams->size();
    for (auto it = disc_streams->begin(); it != disc_streams->end();) {
      StreamStateInfo state;
      state.stream_type = *it;
      state.stream_state = StreamState::DISCONNECTED;
      strms.push_back(state);
      StreamContext *context = contexts->FindOrAddByType(*it);
      context->stream_state = StreamState::DISCONNECTED;
      it++;
    }
  } else if(control_type == StreamControlType::Connect) {
    std::vector<StreamConnect> *conn_streams = tracker_.GetConnStreams();
    uint32_t prev_state = tracker_.PreviousStateId();
    for (auto it = conn_streams->begin(); it != conn_streams->end(); it++) {
      StreamStateInfo state;
      StreamContext *context = contexts->FindOrAddByType(it->stream_type);
      context->stream_state = StreamState::DISCONNECTED;
      if(prev_state == StreamTracker::kStateConnecting) {
        state.stream_type = it->stream_type;
        state.stream_state = StreamState::DISCONNECTED;
        strms.push_back(state);
      }
    }
  }
  callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);
}

void StreamTracker::StateIdle::OnExit() {

}

bool StreamTracker::StateIdle::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);
  GattPendingData *gatt_pending_data = strm_mgr_->GetGattPendingData();

  switch (event) {
    case BAP_CONNECT_REQ_EVT: {
      // check if the PACS client is connected to remote device
      PacsClient *pacs_client = strm_mgr_->GetPacsClient();
      uint16_t pacs_client_id = strm_mgr_->GetPacsClientId();
      ConnectionState pacs_state = strm_mgr_->GetPacsState();
      if(pacs_state == ConnectionState::DISCONNECTED ||
            pacs_state == ConnectionState::DISCONNECTING ||
            pacs_state == ConnectionState::CONNECTING) {
        // move the state to connecting and initiate pacs connection
        pacs_client->Connect(pacs_client_id, strm_mgr_->GetAddress(), false);
        if(gatt_pending_data->pacs_pending_cmd == GattPendingCmd::NONE) {
          gatt_pending_data->pacs_pending_cmd =
                              GattPendingCmd::GATT_CONN_PENDING;
        }
        tracker_.TransitionTo(StreamTracker::kStateConnecting);
      } else if(pacs_state == ConnectionState::CONNECTED) {
        // pacs is already connected so initiate
        // pacs service discovry now and move the state to connecting
        pacs_client->StartDiscovery(pacs_client_id, strm_mgr_->GetAddress());
        tracker_.TransitionTo(StreamTracker::kStateConnecting);
      }
    } break;
    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}

void StreamTracker::StateConnecting::OnEnter() {
  LOG(INFO) << ": StreamTracker State: Connecting";
  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  std::vector<StreamConnect> *conn_streams = tracker_.GetConnStreams();

  StreamControlType control_type = tracker_.GetControlType();

  if(control_type != StreamControlType::Connect) return;

  ConnectionState pacs_state = strm_mgr_->GetPacsState();
  LOG(WARNING) << __func__  << ": size: " << conn_streams->size();
  for (auto it = conn_streams->begin(); it != conn_streams->end();) {
    StreamStateInfo state;
    StreamContext *context = contexts->FindOrAddByType(it->stream_type);
    context->stream_state = StreamState::CONNECTING;
    if(pacs_state == ConnectionState::DISCONNECTED ||
       pacs_state == ConnectionState::CONNECTING) {
      context->connection_state = IntConnectState::PACS_CONNECTING;
    } else if(pacs_state == ConnectionState::CONNECTED) {
      context->connection_state = IntConnectState::PACS_DISCOVERING;
    }
    state.stream_type = it->stream_type;
    state.stream_state = StreamState::CONNECTING;
    strms.push_back(state);
    it++;
  }
  callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);

  TimeoutReason reason = TimeoutReason::STATE_TRANSITION;
  state_transition_timer = tracker_.SetTimer("StateConnectingTimer",
                       &timeout, reason, ((conn_streams->size()) *
                       (static_cast<uint64_t>(TimeoutVal::ConnectingTimeout))));
  if (state_transition_timer == nullptr) {
    LOG(ERROR) << __func__ << ": StateConnecting: Alarm not allocated.";
    return;
  }
}

void StreamTracker::StateConnecting::OnExit() {
  LOG(INFO) << __func__ <<": StateConnecting";
  tracker_.ClearTimer(state_transition_timer, "StateConnectingTimer");
}


void StreamTracker::StateConnecting::DeriveDeviceType(
                                     PacsDiscovery *pacs_discovery) {
  // derive the device type based on sink pac records
  std::vector<CodecConfig> *pac_records = &pacs_discovery->sink_pac_records;
  uint8_t max_chnl_count = 0;

  // chnl count Audio location  Type of device           No of ASEs
  // 1          Left or Right   Earbud                   1 ASE per Earbud
  // 1          Left and Right  Stereo Headset ( 2 CIS)  2 ASEs
  // 2          Left and Right  Stereo Headset ( 1 CIS)  1 ASE
  // 2          Left or Right   Earbud                   1 ASE per Earbud

  for (auto j = pac_records->begin(); j != pac_records->end();j++) {
    CodecConfig *dst = &(*j);
    if(static_cast<uint16_t> (dst->channel_mode) &
       static_cast<uint16_t> (CodecChannelMode::CODEC_CHANNEL_MODE_STEREO)) {
      max_chnl_count = 2;
    } else if(!max_chnl_count &&
           static_cast<uint16_t> (dst->channel_mode) &
           static_cast<uint16_t> (CodecChannelMode::CODEC_CHANNEL_MODE_MONO)) {
      max_chnl_count = 1;
    }
  }

  if(pacs_discovery->sink_locations & ucast::AUDIO_LOC_LEFT &&
     pacs_discovery->sink_locations & ucast::AUDIO_LOC_RIGHT) {
    if(max_chnl_count == 2) {
      strm_mgr_->UpdateDevType(DeviceType::HEADSET_SPLIT_STEREO);
    } else if (max_chnl_count == 1) {
      strm_mgr_->UpdateDevType(DeviceType::HEADSET_STEREO);
    }
  } else if(pacs_discovery->sink_locations & ucast::AUDIO_LOC_LEFT ||
            pacs_discovery->sink_locations & ucast::AUDIO_LOC_RIGHT) {
    strm_mgr_->UpdateDevType(DeviceType::EARBUD);
  }
}

bool StreamTracker::StateConnecting::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);

  std::vector<StreamConnect> *conn_streams = tracker_.GetConnStreams();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  GattPendingData *gatt_pending_data = strm_mgr_->GetGattPendingData();

  LOG(WARNING) << __func__  << ": conn_streams: " << conn_streams->size();
  uint8_t num_conn_streams = 0;
  if(conn_streams) {
     num_conn_streams = conn_streams->size();
  }
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  AscsClient *ascs_client = strm_mgr_->GetAscsClient();

  LOG(WARNING) << __func__  << ": audio_strms: " << audio_strms->size();

  switch (event) {
    case BAP_DISCONNECT_REQ_EVT: {

      // expect the disconnection for same set of streams connection
      // has initiated ex: if connect is issued for media (tx), voice(tx & rx)
      // then disconnect is expected for media (tx), voice(tx & rx).

      // based on connection state, issue the relevant commands and move
      // the state to disconnecting
      // issue the release opertion if for any stream ASE operation is
      // initiated

      // upate the control type and streams also
      BapDisconnect *evt_data = (BapDisconnect *) p_data;

      tracker_.UpdateControlType(StreamControlType::Disconnect);

      tracker_.UpdateStreams(&evt_data->streams);

      StreamContexts *contexts = strm_mgr_->GetStreamContexts();
      AscsClient *ascs_client = strm_mgr_->GetAscsClient();

      std::vector<AseReleaseOp> ase_ops;
      std::vector<StreamType> *disc_streams = tracker_.GetStreams();

      LOG(WARNING) << __func__  << ": disc_streams: " << disc_streams->size();

      for (auto it = disc_streams->begin(); it != disc_streams->end(); it++) {
        StreamContext *context = contexts->FindOrAddByType(*it);
        if(context->connection_state == IntConnectState::ASCS_DISCOVERED) {
          UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);

          if(stream->ase_state == ascs::ASE_STATE_CODEC_CONFIGURED) {
            LOG(WARNING) << __func__  << " going for ASCS release op";
            AseReleaseOp release_op = {
                                       .ase_id = stream->ase_id
                                      };
            ase_ops.push_back(release_op);
            stream->ase_pending_cmd = AscsPendingCmd::RELEASE_ISSUED;
            // change the overall state to starting
            stream->overall_state = StreamTracker::kStateDisconnecting;
          }
        }
      }

      LOG(WARNING) << __func__  << ": ase_ops size: " << ase_ops.size();

      // send consolidated release command to ASCS client
      if(ase_ops.size()) {
        ascs_client->Release(ASCS_CLIENT_ID, strm_mgr_->GetAddress(), ase_ops);
      }

      tracker_.TransitionTo(StreamTracker::kStateDisconnecting);

    } break;
    case PACS_CONNECTION_STATE_EVT: {
      PacsConnectionState *pacs_state =  (PacsConnectionState *) p_data;

      PacsClient *pacs_client = strm_mgr_->GetPacsClient();
      uint16_t pacs_client_id = strm_mgr_->GetPacsClientId();

      LOG(WARNING) << __func__
                   <<": pacs_state: " << static_cast<int>(pacs_state->state);
      if(pacs_state->state == ConnectionState::CONNECTED) {
        // now send the PACS discovery
        gatt_pending_data->pacs_pending_cmd = GattPendingCmd::NONE;
        pacs_client->StartDiscovery(pacs_client_id, strm_mgr_->GetAddress());
      } else if(pacs_state->state == ConnectionState::DISCONNECTED) {
        gatt_pending_data->pacs_pending_cmd = GattPendingCmd::NONE;
        tracker_.HandleInternalDisconnect(false);
        return false;
      }

      for (uint8_t i = 0; i < num_conn_streams ; i++) {
        StreamConnect conn_stream = conn_streams->at(i);
        StreamContext *context = contexts->FindOrAddByType(
                                           conn_stream.stream_type);
        if(pacs_state->state == ConnectionState::CONNECTED) {
          context->connection_state = IntConnectState::PACS_DISCOVERING;
        }
      }
    } break;

    case PACS_DISCOVERY_RES_EVT: {
      PacsDiscovery pacs_discovery_ =  *((PacsDiscovery *) p_data);
      GattState ascs_state = strm_mgr_->GetAscsState();
      GattPendingData *gatt_pending_data = strm_mgr_->GetGattPendingData();

      bool context_supported = false;
      // check the status
      if(pacs_discovery_.status) {
        tracker_.HandleInternalDisconnect(false);
        LOG(WARNING) << __func__  << " PACS discovery failed";
        return false;
      }

      tracker_.UpdatePacsDiscovery(pacs_discovery_);

      // Derive the device type based on pacs discovery results
      DeriveDeviceType((PacsDiscovery *) p_data);

      // check if supported audio contexts has required contexts
      for (auto it = conn_streams->begin(); it != conn_streams->end(); it++) {
        StreamType stream = it->stream_type;
        if(stream.direction == ASE_DIRECTION_SINK) {
          if(stream.audio_context & pacs_discovery_.supported_contexts) {
            context_supported = true;
          }
        } else if(stream.direction == ASE_DIRECTION_SRC) {
          if((static_cast<uint64_t>(stream.audio_context) << 16) &
               pacs_discovery_.supported_contexts) {
            context_supported = true;
          }
        }
      }

      if(!context_supported) {
        LOG(ERROR) << __func__  << " No Matching Supported Contexts found";
        tracker_.HandleInternalDisconnect(false);
        break;
      }

      // if not present send the BAP callback as disconnected
      // compare the codec configs from upper layer to remote dev
      // sink or src PACS records/capabilities.

      // go for ASCS discovery only when codec configs are decided

      for (uint8_t i = 0; i < num_conn_streams ; i++) {
        StreamConnect conn_stream = conn_streams->at(i);
        // TODO for now will pick directly first set of Codec and QOS configs

        uint8_t index = tracker_.ChooseBestCodec(conn_stream.stream_type,
                                             &conn_stream.codec_qos_config_pair,
                                             &pacs_discovery_);
        if(index != 0XFF) {
          CodecQosConfig entry = conn_stream.codec_qos_config_pair.at(index);
          CodecConfig codec_config = entry.codec_config;
          QosConfig qos_config = entry.qos_config;

          int_strm_trackers_.FindOrAddBytrackerType(conn_stream.stream_type,
                                    0x00, qos_config.ascs_config.cig_id,
                                    qos_config.ascs_config.cis_id,
                                    codec_config, qos_config);
          StreamContext *context = contexts->FindOrAddByType(
                                             conn_stream.stream_type);
          context->codec_config = codec_config;
          context->req_qos_config = qos_config;
        } else {
          LOG(ERROR) << __func__  << " no matching codec found for stream";
        }
      }

      // check if any match between upper layer codec and remote dev's
      // pacs records
      if(!int_strm_trackers_.size()) {
        LOG(WARNING) << __func__ << "No Matching codec found for all streams";
        tracker_.HandleInternalDisconnect(false);
        return false;
      }

      if(ascs_state == GattState::CONNECTED) {
        LOG(WARNING) << __func__  << " going for ASCS discovery" ;
        // now send the ASCS discovery
        ascs_client->StartDiscovery(ASCS_CLIENT_ID, strm_mgr_->GetAddress());
      } else if(ascs_state == GattState::DISCONNECTED) {
        LOG(WARNING) << __func__  << " going for ASCS conneciton" ;
        ascs_client->Connect(ASCS_CLIENT_ID, strm_mgr_->GetAddress(), false);
        if(gatt_pending_data->ascs_pending_cmd == GattPendingCmd::NONE) {
          gatt_pending_data->ascs_pending_cmd =
                              GattPendingCmd::GATT_CONN_PENDING;
        }
      }

      for (uint8_t i = 0; i < num_conn_streams ; i++) {
        StreamConnect conn_stream = conn_streams->at(i);
        StreamContext *context = contexts->FindOrAddByType(
                                             conn_stream.stream_type);
        if(ascs_state == GattState::CONNECTED) {
          context->connection_state = IntConnectState::ASCS_DISCOVERING;
        } else if(ascs_state == GattState::DISCONNECTED) {
          context->connection_state = IntConnectState::ASCS_CONNECTING;
        }
      }
    } break;

    case ASCS_CONNECTION_STATE_EVT: {
      AscsConnectionState *ascs_state =  (AscsConnectionState *) p_data;
      AscsClient *ascs_client = strm_mgr_->GetAscsClient();
      //uint16_t pacs_client_id = strm_mgr_->GetPacsClientId();
      if(ascs_state->state == GattState::CONNECTED) {
        LOG(WARNING) << __func__ << " ASCS connected";
        // now send the ASCS discovery
        gatt_pending_data->ascs_pending_cmd = GattPendingCmd::NONE;
        ascs_client->StartDiscovery(ASCS_CLIENT_ID, strm_mgr_->GetAddress());
      } else if(ascs_state->state == GattState::DISCONNECTED) {
        LOG(WARNING) << __func__ << " ASCS Disconnected";
        gatt_pending_data->ascs_pending_cmd = GattPendingCmd::NONE;
        tracker_.HandleInternalDisconnect(false);
        return false;
      }

      for (uint8_t i = 0; i < num_conn_streams ; i++) {
        StreamConnect conn_stream = conn_streams->at(i);
        StreamContext *context = contexts->FindOrAddByType(
                                             conn_stream.stream_type);
        if(ascs_state->state == GattState::CONNECTED) {
          context->connection_state = IntConnectState::ASCS_DISCOVERING;
        }
      }
    } break;
    case ASCS_DISCOVERY_RES_EVT: {
      AscsDiscovery ascs_discovery_ =  *((AscsDiscovery *) p_data);
      std::vector<AseCodecConfigOp> ase_ops;
      AscsClient *ascs_client = strm_mgr_->GetAscsClient();
      std::vector<AseParams> ase_list = ascs_discovery_.ase_value_list;
      // check the status
      if(ascs_discovery_.status) {
        tracker_.HandleInternalDisconnect(false);
        return false;
      }

      for (uint8_t i = 0; i < num_conn_streams ; i++) {
        StreamConnect conn_stream = conn_streams->at(i);
        StreamContext *context = contexts->FindOrAddByType(
                                             conn_stream.stream_type);
        context->connection_state = IntConnectState::ASCS_DISCOVERED;
      }

      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
      StreamContexts *contexts = strm_mgr_->GetStreamContexts();

      // create the UcastAudioStream for each ASEs (ase id)
      // check if the entry is present, if not create and add it to list
      // find out number of ASEs which are in IDLE state
      for (auto & ase : ase_list) {
        audio_strms->FindOrAddByAseId(ase.ase_id, ase.ase_state);
      }

      std::vector<int> state_ids = { StreamTracker::kStateIdle };
      std::vector<UcastAudioStream *> streams = audio_strms->
                                                GetStreamsByStates(state_ids);

      LOG(WARNING) << __func__  << " num of strms " <<  streams.size();

      // check how many stream connections are requested and
      // how many streams(ASEs) are available for processing
      // check if we have sufficient number of streams(ASEs) for
      // the given set of connection requirement
      if(streams.size() >= int_strm_trackers_.size()) {
        uint8_t num_conn_streams = int_strm_trackers_.size();
        for (uint8_t i = 0; i < num_conn_streams ; i++) {
          UcastAudioStream *stream = streams.at(i);
          IntStrmTracker *tracker = int_strm_trackers_.FindByIndex(i);
          stream->audio_context = tracker->strm_type.type;
          stream->direction = tracker->strm_type.direction;
          stream->control_type = StreamControlType::Connect;
          stream->ase_pending_cmd = AscsPendingCmd::NONE;
          stream->cis_pending_cmd = CisPendingCmd::NONE;
          stream->codec_config = tracker->codec_config;
          stream->req_qos_config = tracker->qos_config;
          stream->qos_config = tracker->qos_config;
          stream->cig_id = tracker->cig_id;
          stream->cis_id = tracker->cis_id;

          StreamContext *context = contexts->FindOrAddByType(tracker->strm_type);
          context->virtual_attach = false;
          context->cig_id = tracker->cig_id;
          context->cis_id = tracker->cis_id;

          // associate the Audio stream to tracker
          // and streaming context using ase id
          context->ase_id = tracker->ase_id = stream->ase_id;

          tracker_.PrepareCodecConfigPayload(&ase_ops, stream);
        }

        if(!ase_ops.empty()) {
          ascs_client->CodecConfig(ASCS_CLIENT_ID,
                       strm_mgr_->GetAddress(), ase_ops);
        } else {
          tracker_.HandleInternalDisconnect(false);
          break;
        }

        // update the states to connecting or other internal states
        for (uint8_t i = 0; i < num_conn_streams ; i++) {
          UcastAudioStream *stream = streams.at(i);
          stream->ase_pending_cmd = AscsPendingCmd::CODEC_CONFIG_ISSUED;
          stream->overall_state = kStateConnecting;
        }
      } else {
        //TODO to handle :: remote device has less ASEs
      }
    } break;

    case ASCS_ASE_STATE_EVT: {
      tracker_.HandleAseStateEvent(p_data, StreamControlType::Connect,
                                   &int_strm_trackers_);
    } break;

    case ASCS_ASE_OP_FAILED_EVT: {
      tracker_.HandleAseOpFailedEvent(p_data);
    } break;

    case CIS_GROUP_STATE_EVT: {
      tracker_.HandleCigStateEvent(event, p_data, &int_strm_trackers_);
    } break;

    case BAP_TIME_OUT_EVT: {
      tracker_.OnTimeout(p_data);
    } break;

    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}


void StreamTracker::StateConnected::OnEnter() {
  LOG(INFO) << "StreamTracker State: Connected";

  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  std::vector<StreamConfigInfo> stream_configs;
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  PacsDiscovery *pacs_discovery_ = tracker_.GetPacsDiscovery();
  StreamControlType control_type = tracker_.GetControlType();
  std::vector<StreamType> conv_streams;

  if(control_type != StreamControlType::Connect &&
     control_type != StreamControlType::Stop &&
     control_type != StreamControlType::Reconfig) {
    return;
  }

  if(control_type == StreamControlType::Connect) {
    std::vector<StreamConnect> *conn_streams = tracker_.GetConnStreams();
    for (auto it = conn_streams->begin(); it != conn_streams->end();) {
      StreamType type = it->stream_type;
      conv_streams.push_back(type);
      it++;
    }
    LOG(WARNING) << __func__  << " size " << conn_streams->size();
  } else if(control_type == StreamControlType::Reconfig) {
    std::vector<StreamReconfig> *reconf_streams = tracker_.GetReconfStreams();
    for (auto it = reconf_streams->begin();
                         it != reconf_streams->end();) {
      StreamType type = it->stream_type;
      conv_streams.push_back(type);
      it++;
    }
    LOG(WARNING) << __func__  << " size " << reconf_streams->size();
  } else {
    conv_streams =  *tracker_.GetStreams();
  }

  if(control_type == StreamControlType::Connect ||
     control_type == StreamControlType::Reconfig) {
    for (auto it = conv_streams.begin();
                         it != conv_streams.end();) {
      StreamContext *context = contexts->FindOrAddByType(*it);
      UcastAudioStream *stream = audio_strms->FindByStreamType(
                (*it).type, (*it).direction);
      // avoid duplicate updates
      if(stream && context && pacs_discovery_ &&
         context->stream_state != StreamState::CONNECTED) {
        StreamConfigInfo config;
        config.stream_type = *it;
        config.codec_config = stream->codec_config;
        config.qos_config = stream->qos_config;
        if(config.stream_type.direction == ASE_DIRECTION_SINK) {
          config.audio_location = pacs_discovery_->sink_locations;
          config.codecs_selectable = pacs_discovery_->sink_pac_records;
        } else if(config.stream_type.direction == ASE_DIRECTION_SRC) {
          config.audio_location = pacs_discovery_->src_locations;
          config.codecs_selectable = pacs_discovery_->src_pac_records;
        }
        stream_configs.push_back(config);
      }
      it++;
    }

    if(stream_configs.size()) {
      callbacks->OnStreamConfig(strm_mgr_->GetAddress(), stream_configs);
    }
  }

  for (auto it = conv_streams.begin();
                       it != conv_streams.end();) {
    StreamContext *context = contexts->FindOrAddByType(*it);
    // avoid duplicate updates
    if( context->stream_state != StreamState::CONNECTED) {
      StreamStateInfo state;
      state.stream_type = *it;
      state.stream_state = StreamState::CONNECTED;
      context->stream_state = StreamState::CONNECTED;
      strms.push_back(state);
    }
    it++;
  }

  if(strms.size()) {
    callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);
  }
}

void StreamTracker::StateConnected::OnExit() {

}

bool StreamTracker::StateConnected::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);
  switch (event) {
    case BAP_DISCONNECT_REQ_EVT: {
      tracker_.HandleDisconnect(p_data, StreamTracker::kStateConnected);
    } break;

    case BAP_START_REQ_EVT: {
      PacsClient *pacs_client = strm_mgr_->GetPacsClient();
      uint16_t pacs_client_id = strm_mgr_->GetPacsClientId();

      BapStart *evt_data = (BapStart *) p_data;

      tracker_.UpdateControlType(StreamControlType::Start);

      tracker_.UpdateStreams(&evt_data->streams);

      pacs_client->GetAudioAvailability(pacs_client_id,
                                        strm_mgr_->GetAddress());

      tracker_.TransitionTo(StreamTracker::kStateStarting);
    } break;

    case BAP_RECONFIG_REQ_EVT: {
      BapReconfig *evt_data = (BapReconfig *) p_data;

      tracker_.UpdateControlType(StreamControlType::Reconfig);
      tracker_.UpdateReconfStreams(&evt_data->streams);

      StreamContexts *contexts = strm_mgr_->GetStreamContexts();
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

      std::vector<StreamReconfig> reconf_streams = evt_data->streams;

      // check the first entries configuraiton
      StreamReconfig reconf_stream = reconf_streams.at(0);

      // check if codec reconfiguration or qos reconfiguration
      if(reconf_stream.reconf_type == StreamReconfigType::CODEC_CONFIG) {
        PacsClient *pacs_client = strm_mgr_->GetPacsClient();
        uint16_t pacs_client_id = strm_mgr_->GetPacsClientId();

        // pacs is already connected so initiate
        // pacs service discovry now and move the state to reconfiguring
        pacs_client->StartDiscovery(pacs_client_id, strm_mgr_->GetAddress());

        tracker_.TransitionTo(StreamTracker::kStateReconfiguring);
      } else if (reconf_stream.reconf_type ==
                          StreamReconfigType::QOS_CONFIG) {

        // now get the stream using stream type and direction
        for (auto it = reconf_streams.begin();
                             it != reconf_streams.end(); it++) {
          StreamContext *context = contexts->FindOrAddByType(it->stream_type);
          UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
          if (stream != nullptr && stream->overall_state ==
                                 StreamTracker::kStateConnected) {
            CodecQosConfig entry = it->codec_qos_config_pair.at(0);
            QosConfig qos_config = entry.qos_config;
            stream->codec_config = entry.codec_config;
            stream->req_qos_config = entry.qos_config;
            stream->qos_config = entry.qos_config;
            context->req_qos_config = entry.qos_config;
            stream->cig_id = context->cig_id = qos_config.ascs_config.cig_id;
            stream->cis_id = context->cis_id = qos_config.ascs_config.cis_id;

            tracker_.ChooseBestQos(&stream->req_qos_config,
                               &stream->pref_qos_params,
                               &stream->qos_config,
                               StreamTracker::kStateConnected);
          }
        }

        // now create the group
        for (auto it = reconf_streams.begin();
                             it != reconf_streams.end(); it++) {
          StreamContext *context = contexts->FindOrAddByType(it->stream_type);
          UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
          if (stream != nullptr && stream->overall_state ==
                                 StreamTracker::kStateConnected) {
            QosConfig *qos_config = &stream->qos_config;

            CisInterface *cis_intf = strm_mgr_->GetCisInterface();
            IsoHciStatus status =  cis_intf->CreateCig(strm_mgr_->GetAddress(),
                                                       true,
                                                       qos_config->cig_config,
                                                       qos_config->cis_configs);

            if( status == IsoHciStatus::ISO_HCI_SUCCESS) {
              stream->cig_state = CigState::CREATED;
            } else if (status == IsoHciStatus::ISO_HCI_IN_PROGRESS) {
              stream->cis_pending_cmd = CisPendingCmd::CIG_CREATE_ISSUED;
            } else {
              LOG(WARNING) << __func__  << "CIG create Failed";
            }
             stream->overall_state = StreamTracker::kStateReconfiguring;
          }
        }
        // move the state to reconfiguring
        tracker_.TransitionTo(StreamTracker::kStateReconfiguring);
      }

    } break;
    case PACS_CONNECTION_STATE_EVT: {
      tracker_.HandlePacsConnectionEvent(p_data);
    } break;
    case ASCS_CONNECTION_STATE_EVT: {
      tracker_.HandleAscsConnectionEvent(p_data);
    } break;
    case ASCS_ASE_STATE_EVT: {
      AscsState *ascs =  ((AscsState *) p_data);
      if(ascs->ase_params.ase_state == ascs::ASE_STATE_RELEASING) {
        tracker_.HandleRemoteDisconnect(ASCS_ASE_STATE_EVT, p_data, StateId());
      } else if(ascs->ase_params.ase_state ==
                              ascs::ASE_STATE_CODEC_CONFIGURED) {
        tracker_.HandleRemoteReconfig(ASCS_ASE_STATE_EVT, p_data, StateId());
      }
    } break;
    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}


void StreamTracker::StateStarting::OnEnter() {
  LOG(INFO) << "StreamTracker State: Starting";
  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  std::vector<StreamType> *start_streams = tracker_.GetStreams();
  LOG(WARNING) << __func__  << ": size: " << start_streams->size();
  StreamControlType control_type = tracker_.GetControlType();

  if(control_type != StreamControlType::Start) return;

  for (auto it = start_streams->begin(); it != start_streams->end(); it++) {
    StreamStateInfo state;
    state.stream_type = *it;
    state.stream_state = StreamState::STARTING;
    strms.push_back(state);
    StreamContext *context = contexts->FindOrAddByType(*it);
    context->stream_state = StreamState::STARTING;

    int_strm_trackers_.FindOrAddBytrackerType(*it,
                              context->ase_id, context->cig_id,
                              context->cis_id,
                              context->codec_config, context->qos_config);
  }
  callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);

  TimeoutReason reason = TimeoutReason::STATE_TRANSITION;
  state_transition_timer = tracker_.SetTimer("StateStartingTimer",
        &timeout, reason, ((start_streams->size()) *
        (static_cast<uint64_t>(TimeoutVal::StartingTimeout))));
  if (state_transition_timer == nullptr) {
    LOG(ERROR) << __func__  << ": StateStarting: Alarm not allocated.";
    return;
  }
}

void StreamTracker::StateStarting::OnExit() {
  LOG(INFO) << __func__ <<": StateStarting";
  tracker_.ClearTimer(state_transition_timer, "StateStartingTimer");
}

bool StreamTracker::StateStarting::CheckAndUpdateStreamingState() {
  //  to check for all internal trackers are moved to
  // streaming state then update it upper layers
  std::vector<IntStrmTracker *> *all_trackers =
                      int_strm_trackers_.GetTrackerList();
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  uint8_t num_strms_in_streaming = 0;

  bool pending_cmds = false;

  // check if any pending commands are present
  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    if(stream && (stream->cis_pending_cmd != CisPendingCmd::NONE ||
                  stream->ase_pending_cmd != AscsPendingCmd::NONE)) {
      LOG(WARNING) << __func__  << " cis_pending_cmd "
                   << loghex(static_cast <uint8_t>(stream->cis_pending_cmd));
      LOG(WARNING) << __func__  << " ase_pending_cmd "
                   << loghex(static_cast <uint8_t>(stream->ase_pending_cmd));
      pending_cmds = true;
      break;
    }
  }

  if(pending_cmds) {
    LOG(WARNING) << __func__  << " Pending commands left";
    return false;
  }

  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    if(stream->ase_state == ascs::ASE_STATE_STREAMING &&
       stream->cis_state == CisState::ESTABLISHED) {
      num_strms_in_streaming++;
    }
  }

  if(int_strm_trackers_.size() != num_strms_in_streaming) {
    LOG(WARNING) << __func__  << "Not all streams moved to streaming";
    return false;
  }

  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    stream->overall_state = StreamTracker::kStateStreaming;
  }

  // all streams are moved to streaming state
  tracker_.TransitionTo(StreamTracker::kStateStreaming);
  return true;
}

bool StreamTracker::StateStarting::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);
  switch (event) {
    case BAP_DISCONNECT_REQ_EVT: {
      tracker_.HandleDisconnect(p_data, StreamTracker::kStateStarting);
    } break;
    case BAP_STOP_REQ_EVT: {
      tracker_.HandleStop(p_data, StreamTracker::kStateStarting);
    } break;
    case PACS_CONNECTION_STATE_EVT: {
      tracker_.HandlePacsConnectionEvent(p_data);
    } break;
    case PACS_AUDIO_CONTEXT_RES_EVT: {
      // check for all stream start requests, stream contexts are
      // part of available contexts
      PacsAvailableContexts *pacs_contexts = (PacsAvailableContexts *) p_data;
      AscsClient *ascs_client = strm_mgr_->GetAscsClient();
      StreamContexts *contexts = strm_mgr_->GetStreamContexts();
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
      bool ignore_event = false;

      std::vector<AseEnableOp> ase_ops;
      std::vector<StreamType> *start_streams = tracker_.GetStreams();

      // check if supported audio contexts has required contexts
      for(auto it = start_streams->begin(); it != start_streams->end();) {
        bool context_supported = false;
        if(it->direction == ASE_DIRECTION_SINK) {
          if(it->audio_context & pacs_contexts->available_contexts) {
            context_supported = true;
          }
        } else if(it->direction == ASE_DIRECTION_SRC) {
          if((static_cast<uint64_t>(it->audio_context) << 16) &
               pacs_contexts->available_contexts) {
            context_supported = true;
          }
        }
        if(context_supported) {
          it++;
        } else {
          it = start_streams->erase(it);
          // TODO to update the disconnected callback
        }
      }

      if(start_streams->empty()) {
        LOG(ERROR) << __func__  << " No Matching available Contexts found";
        tracker_.TransitionTo(StreamTracker::kStateConnected);
        break;
      }

      for (auto it = start_streams->begin(); it != start_streams->end(); it++) {
        StreamContext *context = contexts->FindOrAddByType(*it);
        UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
        if (stream != nullptr && stream->overall_state ==
                               StreamTracker::kStateStarting) {
          ignore_event = true;
          break;
        }
      }

      if(ignore_event) break;

      for(auto it = start_streams->begin(); it != start_streams->end(); it++) {
        StreamContext *context = contexts->FindOrAddByType(*it);
        std::vector<uint8_t> meta_data;
        uint8_t len = LTV_LEN_STRM_AUDIO_CONTEXTS;
        uint8_t type = LTV_TYPE_STRM_AUDIO_CONTEXTS;
        uint16_t value = (*it).audio_context;
        meta_data.insert(meta_data.end(), &len, &len + 1);
        meta_data.insert(meta_data.end(), &type, &type + 1);
        meta_data.insert(meta_data.end(), ((uint8_t *)&value),
                                ((uint8_t *)&value) + sizeof(uint16_t));

        LOG(WARNING) << __func__  << "going for ASCS enable op";
        AseEnableOp enable_op = {
                              .ase_id = context->ase_id,
                              .meta_data_len =
                               static_cast <uint8_t> (meta_data.size()),
                              .meta_data = meta_data // media or voice
                            };
        ase_ops.push_back(enable_op);
      }

      // send consolidated enable command to ASCS client
      if(ase_ops.size()) {
        ascs_client->Enable(ASCS_CLIENT_ID, strm_mgr_->GetAddress(), ase_ops);
      }

      for (auto it = start_streams->begin(); it != start_streams->end(); it++) {
        StreamContext *context = contexts->FindOrAddByType(*it);
        UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
        if (stream != nullptr && stream->overall_state ==
                               StreamTracker::kStateConnected) {
          // change the connection state to enable issued
          stream->ase_pending_cmd = AscsPendingCmd::ENABLE_ISSUED;
          // change the overall state to starting
          stream->overall_state = StreamTracker::kStateStarting;
        }
      }
    } break;
    case ASCS_CONNECTION_STATE_EVT: {
      tracker_.HandleAscsConnectionEvent(p_data);
    } break;
    case ASCS_ASE_STATE_EVT: {
      // to handle remote driven operations
      // check the state and if the state is Enabling
      // proceed with cis creation
      AscsState *ascs =  ((AscsState *) p_data);

      if(!tracker_.ValidateAseUpdate(p_data, &int_strm_trackers_,
                                     StreamTracker::kStateStarting)) {
        break;
      }

      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

      if (ascs->ase_params.ase_state == ascs::ASE_STATE_ENABLING) {
        // change the connection state to ENABLING
        CisInterface *cis_intf = strm_mgr_->GetCisInterface();

        // check for Enabling notification is received for all ASEs
        std::vector<IntStrmTracker *> *all_trackers =
                            int_strm_trackers_.GetTrackerList();

        uint8_t num_enabling_notify = 0;

        for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
          UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
          if(stream->ase_state == ascs::ASE_STATE_ENABLING) {
            num_enabling_notify++;
          }
        }

        if(int_strm_trackers_.size() != num_enabling_notify) {
          LOG(WARNING) << __func__  << "Enabling notify is not received for all";
          break;
        }

        for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
          UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
          LOG(WARNING) << __func__  << " going for CIS creation ";
          QosConfig *qos_config = &stream->qos_config;
          IsoHciStatus status =  cis_intf->CreateCis(
                                           qos_config->ascs_config.cig_id,
                                           qos_config->ascs_config.cis_id,
                                           strm_mgr_->GetAddress());

          if( status == IsoHciStatus::ISO_HCI_SUCCESS) {
            stream->cis_state = CisState::ESTABLISHED;
          } else if (status == IsoHciStatus::ISO_HCI_IN_PROGRESS) {
            // change the connection state to CIS create issued
            stream->cis_pending_cmd = CisPendingCmd::CIS_CREATE_ISSUED;
          } else {
            LOG(WARNING) << __func__  << "CIS create Failed";
          }
        }

      } else if (ascs->ase_params.ase_state == ascs::ASE_STATE_STREAMING) {
        CheckAndUpdateStreamingState();

      } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_RELEASING) {
        tracker_.HandleRemoteDisconnect(ASCS_ASE_STATE_EVT, p_data, StateId());

      } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_DISABLING) {
        tracker_.HandleRemoteStop(ASCS_ASE_STATE_EVT, p_data, StateId());

      }
    } break;

    case ASCS_ASE_OP_FAILED_EVT: {
      tracker_.HandleAseOpFailedEvent(p_data);
    } break;

    case CIS_STATE_EVT: { // state with streaming
      CisStreamState *data = (CisStreamState *) p_data;
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
      // check if current stream tracker is interested in this CIG update
      std::vector<IntStrmTracker *> int_trackers =
                   int_strm_trackers_.FindByCisId(data->cig_id, data->cis_id);
      if(int_trackers.empty()) {
        LOG(WARNING) << __func__  << "Not intended for this tracker";
        break;
      }

      if(data->state == CisState::ESTABLISHED) {
        // find out the CIS is bidirectional or from air direction
        // cis, if so go for set up data path to eventually send the
        // Receiver start ready on completion of set up data path
        if(data->direction & cis::DIR_FROM_AIR) {
          // setup the datapath for RX
          // find out the stream here
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_FROM_AIR);

          LOG(WARNING) << __func__  << " stream " << stream;
          LOG(WARNING) << __func__  << " DIR_FROM_AIR "
                       << loghex(static_cast <uint8_t> (cis::DIR_FROM_AIR));

          if(stream && int_strm_trackers_.FindByAseId(stream->ase_id)) {
            LOG(WARNING) << __func__  << " stream dir "
                         << loghex(static_cast <uint8_t> (stream->direction));
            LOG(WARNING) << __func__  << " stream ase id "
                         << loghex(static_cast <uint8_t> (stream->ase_id));

            AscsClient *ascs_client = strm_mgr_->GetAscsClient();
            AseStartReadyOp start_ready_op = {
                                              .ase_id = stream->ase_id
                                             };
            std::vector<AseStartReadyOp> ase_ops;
            ase_ops.push_back(start_ready_op);
            ascs_client->StartReady(ASCS_CLIENT_ID,
                         strm_mgr_->GetAddress(), ase_ops);
            stream->cis_state = data->state;
            stream->cis_pending_cmd = CisPendingCmd::NONE;
            stream->ase_pending_cmd = AscsPendingCmd::START_READY_ISSUED;
          }
        }

        if(data->direction & cis::DIR_TO_AIR) {
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_TO_AIR);
          if(stream) {
            stream->cis_state = data->state;
            stream->cis_pending_cmd = CisPendingCmd::NONE;
          }
        }

        CheckAndUpdateStreamingState();

      } else {  // transient states
        UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                   (data->cig_id, data->cis_id,
                                    data->direction);
        if(stream) stream->cis_state = data->state;
      }
    } break;

    case BAP_TIME_OUT_EVT: {
      tracker_.OnTimeout(p_data);
    } break;

    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}


void StreamTracker::StateStreaming::OnEnter() {
  LOG(INFO) << "StreamTracker State: Streaming";
  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  std::vector<StreamType> *start_streams = tracker_.GetStreams();
  LOG(WARNING) << __func__  << " size " << start_streams->size();
  StreamControlType control_type = tracker_.GetControlType();

  if(control_type != StreamControlType::Start) return;

  for (auto it = start_streams->begin(); it != start_streams->end();) {
    StreamStateInfo state;
    state.stream_type = *it;
    state.stream_state = StreamState::STREAMING;
    strms.push_back(state);
    StreamContext *context = contexts->FindOrAddByType(*it);
    context->stream_state = StreamState::STREAMING;
    it++;
  }
  callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);
}

void StreamTracker::StateStreaming::OnExit() {

}

bool StreamTracker::StateStreaming::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);

  switch (event) {
    case BAP_DISCONNECT_REQ_EVT: {
      tracker_.HandleDisconnect(p_data, StreamTracker::kStateStreaming);
    } break;
    case BAP_STOP_REQ_EVT: {
      tracker_.HandleStop(p_data, StreamTracker::kStateStreaming);
    } break;
    case PACS_CONNECTION_STATE_EVT: {
      tracker_.HandlePacsConnectionEvent(p_data);
    } break;
    case ASCS_CONNECTION_STATE_EVT: {
      tracker_.HandleAscsConnectionEvent(p_data);
    } break;
    case ASCS_ASE_STATE_EVT: {
      AscsState *ascs =  ((AscsState *) p_data);
      if(ascs->ase_params.ase_state ==
                              ascs::ASE_STATE_RELEASING) {
        tracker_.HandleRemoteDisconnect(ASCS_ASE_STATE_EVT, p_data, StateId());
      } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_DISABLING) {
        tracker_.HandleRemoteStop(ASCS_ASE_STATE_EVT, p_data, StateId());
      }
    } break;
    case CIS_STATE_EVT: // not needed TODO
      break;
    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}


void StreamTracker::StateStopping::OnEnter() {
  LOG(INFO) << "StreamTracker State: Stopping";

  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  std::vector<StreamType> *stop_streams = tracker_.GetStreams();
  LOG(WARNING) << __func__  << ": size: " << stop_streams->size();
  StreamControlType control_type = tracker_.GetControlType();

  if(control_type != StreamControlType::Stop) return;

  for (auto it = stop_streams->begin();
                       it != stop_streams->end();) {
    StreamStateInfo state;
    state.stream_type = *it;
    state.stream_state = StreamState::STOPPING;
    strms.push_back(state);
    StreamContext *context = contexts->FindOrAddByType(*it);
    context->stream_state = StreamState::STOPPING;

    int_strm_trackers_.FindOrAddBytrackerType(*it,
                              context->ase_id, context->cig_id,
                              context->cis_id,
                              context->codec_config, context->qos_config);
    it++;
  }
  callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);

  TimeoutReason reason = TimeoutReason::STATE_TRANSITION;
  state_transition_timer = tracker_.SetTimer("StateStoppingTimer",
                &timeout, reason, ((stop_streams->size()) *
                (static_cast<uint64_t>(TimeoutVal::StoppingTimeout))));
  if (state_transition_timer == nullptr) {
    LOG(ERROR) << __func__  << ": StateStopping: Alarm not allocated.";
    return;
  }
}

void StreamTracker::StateStopping::OnExit() {
  LOG(INFO) << __func__ <<": StateStopping";
  tracker_.ClearTimer(state_transition_timer, "StateStoppingTimer");
}

bool StreamTracker::StateStopping::TerminateCis(UcastAudioStream *stream) {

  CisInterface *cis_intf = strm_mgr_->GetCisInterface();
  if(stream->cis_state == CisState::ESTABLISHED &&
     stream->ase_state == ascs::ASE_STATE_QOS_CONFIGURED) {
    LOG(WARNING) << __func__  << " going for CIS disconnect ";
    IsoHciStatus status = cis_intf->DisconnectCis(stream->cig_id,
                                                  stream->cis_id,
                                                  stream->direction);
    if(status == IsoHciStatus::ISO_HCI_SUCCESS) {
      stream->cis_pending_cmd = CisPendingCmd::NONE;
      stream->cis_state = CisState::READY;
    } else if(status == IsoHciStatus::ISO_HCI_IN_PROGRESS) {
      stream->cis_pending_cmd = CisPendingCmd::CIS_DESTROY_ISSUED;
    } else {
      LOG(WARNING) << __func__  << "CIS Disconnect Failed";
    }
  }
  return true;
}

bool StreamTracker::StateStopping::CheckAndUpdateStoppedState() {
  //  to check for all internal trackers are moved to
  // cis destroyed state then update the callback
  uint8_t num_strms_in_stopping = 0;
  bool pending_cmds = false;

  std::vector<IntStrmTracker *> *all_trackers =
                      int_strm_trackers_.GetTrackerList();
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

  // check if any pending commands are present
  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    if(stream && (stream->cis_pending_cmd != CisPendingCmd::NONE ||
                  stream->ase_pending_cmd != AscsPendingCmd::NONE)) {
      pending_cmds = true;
      break;
    }
  }

  if(pending_cmds) return false;

  for(auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    if(stream->cis_state == CisState::READY &&
       stream->ase_state == ascs::ASE_STATE_QOS_CONFIGURED) {
      num_strms_in_stopping++;
    }
  }

  if(int_strm_trackers_.size() != num_strms_in_stopping) {
    LOG(WARNING) << __func__  << "Not all streams moved to stopped";
    return false;
  }

  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    stream->overall_state = StreamTracker::kStateConnected;
  }

  tracker_.TransitionTo(StreamTracker::kStateConnected);
  return true;
}

bool StreamTracker::StateStopping::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);
  switch (event) {
    case BAP_DISCONNECT_REQ_EVT:{
      tracker_.HandleDisconnect(p_data, StreamTracker::kStateStopping);
    } break;
    case PACS_CONNECTION_STATE_EVT: {
      tracker_.HandlePacsConnectionEvent(p_data);
    } break;
    case ASCS_CONNECTION_STATE_EVT: {
      tracker_.HandleAscsConnectionEvent(p_data);
    } break;
    case ASCS_ASE_STATE_EVT: {
      // to handle remote driven operations
      AscsState *ascs =  ((AscsState *) p_data);

      if(!tracker_.ValidateAseUpdate(p_data, &int_strm_trackers_,
                                     StreamTracker::kStateStopping)) {
        break;
      }

      // find out the stream for the given ase id
      uint8_t ase_id = ascs->ase_params.ase_id;
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

      UcastAudioStream *stream = audio_strms->FindByAseId(ase_id);

      if(ascs->ase_params.ase_state == ascs::ASE_STATE_DISABLING) {
       if(stream->direction & cis::DIR_FROM_AIR) {
          LOG(WARNING) << __func__  << " sending Stop Ready ";
          AscsClient *ascs_client = strm_mgr_->GetAscsClient();
          AseStopReadyOp stop_ready_op = {
                                .ase_id = stream->ase_id
          };
          std::vector<AseStopReadyOp> ase_ops;
          ase_ops.push_back(stop_ready_op);
          ascs_client->StopReady(ASCS_CLIENT_ID,
                       strm_mgr_->GetAddress(), ase_ops);
          stream->ase_pending_cmd = AscsPendingCmd::STOP_READY_ISSUED;
        } else {
          stream->ase_pending_cmd = AscsPendingCmd::NONE;
        }

      } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_QOS_CONFIGURED) {

        stream->ase_pending_cmd = AscsPendingCmd::NONE;
        // stopped state then issue CIS disconnect
        TerminateCis(stream);
        CheckAndUpdateStoppedState();

      } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_RELEASING) {
        tracker_.HandleRemoteDisconnect(ASCS_ASE_STATE_EVT, p_data, StateId());
      }
    } break;

    case ASCS_ASE_OP_FAILED_EVT: {
      tracker_.HandleAseOpFailedEvent(p_data);
    } break;

    case CIS_STATE_EVT: { // state with streaming
      CisStreamState *data = (CisStreamState *) p_data;
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
      // check if current stream tracker is interested in this CIG update
      std::vector<IntStrmTracker *> int_trackers =
                   int_strm_trackers_.FindByCisId(data->cig_id, data->cis_id);
      if(int_trackers.empty()) {
        LOG(WARNING) << __func__  << "Not intended for this tracker";
        break;
      }
      if(data->state == CisState::ESTABLISHED) {
        if(data->direction & cis::DIR_FROM_AIR) {
          // find out the stream here
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_FROM_AIR);
          if(stream) {
            stream->cis_state = data->state;
            stream->cis_pending_cmd = CisPendingCmd::NONE;
            if(int_strm_trackers_.FindByAseId(stream->ase_id)) {
              TerminateCis(stream);
            }
          }
          CheckAndUpdateStoppedState();
        }

        if(data->direction & cis::DIR_TO_AIR) {
          // find out the stream here
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_TO_AIR);
          if(stream) {
            stream->cis_state = data->state;
            stream->cis_pending_cmd = CisPendingCmd::NONE;
            if(int_strm_trackers_.FindByAseId(stream->ase_id)) {
              TerminateCis(stream);
            }
          }
          CheckAndUpdateStoppedState();
        }

      } else if(data->state == CisState::READY) {
        if(data->direction & cis::DIR_FROM_AIR) {
          // find out the stream here
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_FROM_AIR);
          if(stream) {
            stream->cis_state = data->state;
            stream->cis_pending_cmd = CisPendingCmd::NONE;
          }
        }
        if(data->direction & cis::DIR_TO_AIR) {
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_TO_AIR);
          if(stream) {
            stream->cis_state = data->state;
            stream->cis_pending_cmd = CisPendingCmd::NONE;
          }
        }
        CheckAndUpdateStoppedState();
      } else {  // transient states
        if(data->direction & cis::DIR_FROM_AIR) {
          // find out the stream here
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_FROM_AIR);
          if(stream) stream->cis_state = data->state;
        }
        if(data->direction & cis::DIR_TO_AIR) {
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_TO_AIR);
          if(stream) stream->cis_state = data->state;
        }
      }
    } break;

    case BAP_TIME_OUT_EVT: {
      tracker_.OnTimeout(p_data);
    } break;

    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}

bool StreamTracker::StateDisconnecting::TerminateGattConnection() {
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  GattPendingData *gatt_pending_data = strm_mgr_->GetGattPendingData();
  bool disc_issued = false;
  std::vector<int> ids = { StreamTracker::kStateIdle };
  std::vector<UcastAudioStream *> idle_streams =
                               audio_strms->GetStreamsByStates(ids);

  LOG(WARNING) << __func__ <<" audio_strms size: " << audio_strms->size()
                           <<" idle_streams size: " << idle_streams.size();

  if(!audio_strms->size() || audio_strms->size() == idle_streams.size()) {

    // check if gatt connection can be tear down for ascs & pacs clients
    // all streams are in idle state
    AscsClient *ascs_client = strm_mgr_->GetAscsClient();
    PacsClient *pacs_client = strm_mgr_->GetPacsClient();
    uint16_t pacs_client_id = strm_mgr_->GetPacsClientId();

    ConnectionState pacs_state = strm_mgr_->GetPacsState();
    if((pacs_state == ConnectionState::CONNECTED &&
        gatt_pending_data->pacs_pending_cmd == GattPendingCmd::NONE) ||
       (gatt_pending_data->pacs_pending_cmd ==
                                GattPendingCmd::GATT_CONN_PENDING)) {
      LOG(WARNING) << __func__  << " PACS disconnect ";
      pacs_client->Disconnect(pacs_client_id, strm_mgr_->GetAddress());
      gatt_pending_data->pacs_pending_cmd = GattPendingCmd::GATT_DISC_PENDING;
      disc_issued = true;
    }

    GattState ascs_state = strm_mgr_->GetAscsState();
    if((ascs_state == GattState::CONNECTED &&
        gatt_pending_data->ascs_pending_cmd == GattPendingCmd::NONE) ||
       (gatt_pending_data->ascs_pending_cmd ==
                                GattPendingCmd::GATT_CONN_PENDING)) {
      LOG(WARNING) << __func__  << " ASCS disconnect ";
      ascs_client->Disconnect(ASCS_CLIENT_ID, strm_mgr_->GetAddress());
      gatt_pending_data->ascs_pending_cmd = GattPendingCmd::GATT_DISC_PENDING;
      disc_issued = true;
    }
  }
  return disc_issued;
}

void StreamTracker::StateDisconnecting::OnEnter() {
  LOG(INFO) << "StreamTracker State: Disconnecting";

  // check the previous state i.e connecting, starting, stopping
  // or reconfiguring

  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  std::vector<StreamType> *disc_streams = tracker_.GetStreams();
  LOG(WARNING) << __func__  << ": size: " << disc_streams->size();
  StreamControlType control_type = tracker_.GetControlType();

  if(control_type != StreamControlType::Disconnect) {
    return;
  }

  bool gatt_disc_pending = TerminateGattConnection();

  for (auto it = disc_streams->begin(); it != disc_streams->end();) {
    StreamStateInfo state;
    state.stream_type = *it;
    state.stream_state = StreamState::DISCONNECTING;
    strms.push_back(state);
    StreamContext *context = contexts->FindOrAddByType(*it);
    context->stream_state = StreamState::DISCONNECTING;
    if(context->connection_state == IntConnectState::ASCS_DISCOVERED) {
      int_strm_trackers_.FindOrAddBytrackerType(*it,
                                context->ase_id, context->cig_id,
                                context->cis_id,
                                context->codec_config, context->qos_config);
    }
    it++;
  }
  callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);

  // check if there are no internal stream trackers, then update to
  // upper layer as completely disconnected
  if(!int_strm_trackers_.size() && !gatt_disc_pending) {
    tracker_.TransitionTo(StreamTracker::kStateIdle);
  } else {
    TimeoutReason reason = TimeoutReason::STATE_TRANSITION;
    state_transition_timer = tracker_.SetTimer("StateDisconnectingTimer",
                  &timeout, reason, ((disc_streams->size()) *
                  (static_cast<uint64_t>(TimeoutVal::DisconnectingTimeout))));
    if (state_transition_timer == nullptr) {
      LOG(ERROR) << __func__  << ": StateDisconnecting: Alarm not allocated.";
      return;
    }
  }
}

void StreamTracker::StateDisconnecting::ContinueDisconnection
                                (UcastAudioStream *stream) {

  // check ase state, return if state is not releasing or
  if(stream->ase_state != ascs::ASE_STATE_IDLE &&
     stream->ase_state != ascs::ASE_STATE_CODEC_CONFIGURED &&
     stream->ase_state != ascs::ASE_STATE_RELEASING) {
    LOG(WARNING) << __func__  << " Return as ASE is not moved to right state";
    return;
  }

  CisInterface *cis_intf = strm_mgr_->GetCisInterface();
  uint32_t prev_state = tracker_.PreviousStateId();

  // check for previous state
  if(prev_state == StreamTracker::kStateConnecting ||
     prev_state == StreamTracker::kStateReconfiguring ||
     prev_state == StreamTracker::kStateConnected) {
    if(stream->cig_state == CigState::CREATED &&
       stream->cis_pending_cmd == CisPendingCmd::NONE) {
      LOG(WARNING) << __func__  << " going for CIG removal";
      IsoHciStatus status = cis_intf->RemoveCig(strm_mgr_->GetAddress(),
                              stream->cig_id);
      if( status == IsoHciStatus::ISO_HCI_SUCCESS) {
        stream->cig_state = CigState::INVALID;
        stream->cis_state = CisState::INVALID;
      } else if (status == IsoHciStatus::ISO_HCI_IN_PROGRESS) {
        stream->cis_pending_cmd = CisPendingCmd::CIG_REMOVE_ISSUED;
      } else {
        LOG(WARNING) << __func__  << " CIG removal Failed";
      }
    }
  } else {
    // check if there is no pending CIS command then issue relevant
    // CIS command based on CIS state
    if(stream->cis_pending_cmd != CisPendingCmd::NONE) {
      return;
    }

    if(stream->cis_state == CisState::ESTABLISHED) {
      LOG(WARNING) << __func__  << " going for CIS disconnect ";
      IsoHciStatus status = cis_intf->DisconnectCis(stream->cig_id,
                                                    stream->cis_id,
                                                    stream->direction);
      if(status == IsoHciStatus::ISO_HCI_SUCCESS) {
        stream->cis_pending_cmd = CisPendingCmd::NONE;
        stream->cis_state = CisState::READY;
      } else if(status == IsoHciStatus::ISO_HCI_IN_PROGRESS) {
        stream->cis_pending_cmd = CisPendingCmd::CIS_DESTROY_ISSUED;
      } else {
        LOG(WARNING) << __func__  << " CIS Disconnect Failed";
      }

    }

    if(stream->cis_state == CisState::READY) {
      if(stream->cig_state == CigState::CREATED &&
         stream->cis_pending_cmd == CisPendingCmd::NONE) {
        LOG(WARNING) << __func__  << " going for CIG removal";
        IsoHciStatus status = cis_intf->RemoveCig(strm_mgr_->GetAddress(),
                                stream->cig_id);
        if( status == IsoHciStatus::ISO_HCI_SUCCESS) {
          stream->cig_state = CigState::INVALID;
          stream->cis_state = CisState::INVALID;
        } else if (status == IsoHciStatus::ISO_HCI_IN_PROGRESS) {
          stream->cis_pending_cmd = CisPendingCmd::CIG_REMOVE_ISSUED;
        } else {
          LOG(WARNING) << __func__  << " CIG removal Failed";
        }
      }
    }
  }
}

bool StreamTracker::StateDisconnecting::CheckAndUpdateDisconnectedState() {
  uint32_t prev_state = tracker_.PreviousStateId();
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  bool pending_cmds = false;

  std::vector<IntStrmTracker *> *all_trackers =
                      int_strm_trackers_.GetTrackerList();

  // check if any pending commands are present
  for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
    UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
    if(stream && (stream->cis_pending_cmd != CisPendingCmd::NONE ||
                  stream->ase_pending_cmd != AscsPendingCmd::NONE)) {
      pending_cmds = true;
      break;
    }
  }

  if(pending_cmds) {
    LOG(WARNING) << __func__  << " Pending ASCS/CIS cmds present ";
    return false;
  }

  TerminateGattConnection();

  // check it needs to wait for ASCS & PACS disconnection also
  GattPendingData *gatt_pending_data = strm_mgr_->GetGattPendingData();
  if(gatt_pending_data->ascs_pending_cmd != GattPendingCmd::NONE ||
     gatt_pending_data->pacs_pending_cmd != GattPendingCmd::NONE) {
    LOG(WARNING) << __func__  << " Pending Gatt disc present ";
    return false;
  }

  switch(prev_state) {
    case StreamTracker::kStateConnecting:
    case StreamTracker::kStateReconfiguring:
    case StreamTracker::kStateConnected:  {
      // check for all trackers moved to idle and
      // CIG state is idle if so update it as streams are disconnected
      uint8_t num_strms_disconnected = 0;
      for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
        UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
        if((stream->ase_state == ascs::ASE_STATE_IDLE ||
            stream->ase_state == ascs::ASE_STATE_CODEC_CONFIGURED) &&
           (stream->cig_state == CigState::IDLE ||
            stream->cig_state == CigState::INVALID)) {
          num_strms_disconnected++;
        }
      }

      if(int_strm_trackers_.size() != num_strms_disconnected) {
        LOG(WARNING) << __func__  << "Not disconnected for all streams";
        break;
      } else {
        LOG(ERROR) << __func__  << "Disconnected for all streams";
      }

      for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
        UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
        stream->overall_state = StreamTracker::kStateIdle;
      }

      // update the state to idle
      tracker_.TransitionTo(StreamTracker::kStateIdle);
    } break;
    case StreamTracker::kStateStarting:
    case StreamTracker::kStateStopping:
    case StreamTracker::kStateStreaming: {
      // check for all trackers moved to idle and
      // CIG state is idle if so update it as streams are disconnected
      uint8_t num_strms_disconnected = 0;
      for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
        UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
        if((stream->ase_state == ascs::ASE_STATE_IDLE ||
           stream->ase_state == ascs::ASE_STATE_CODEC_CONFIGURED) &&
           (stream->cig_state == CigState::IDLE ||
           stream->cig_state == CigState::INVALID) &&
           (stream->cis_state == CisState::READY ||
            stream->cis_state == CisState::INVALID)) {
          num_strms_disconnected++;
        }
      }

      if(int_strm_trackers_.size() != num_strms_disconnected) {
        LOG(WARNING) << __func__  << "Not disconnected for all streams";
        break;
      } else {
        LOG(ERROR) << __func__  << "Disconnected for all streams";
      }

      for (auto i = all_trackers->begin(); i != all_trackers->end();i++) {
        UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
        stream->overall_state = StreamTracker::kStateIdle;
      }

      // update the state to idle
      tracker_.TransitionTo(StreamTracker::kStateIdle);
    } break;
    default:
      break;
  }
  return true;
}

void StreamTracker::StateDisconnecting::OnExit() {
  LOG(INFO) << __func__ <<": StateDisconnecting";
  tracker_.ClearTimer(state_transition_timer, "StateDisconnectingTimer");
}

bool StreamTracker::StateDisconnecting::ProcessEvent(uint32_t event,
                                                     void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);
  switch (event) {
    case PACS_CONNECTION_STATE_EVT: {
      PacsConnectionState *pacs_state =  (PacsConnectionState *) p_data;
      GattPendingData *gatt_pending_data = strm_mgr_->GetGattPendingData();
      if(pacs_state->state == ConnectionState::DISCONNECTED) {
        gatt_pending_data->pacs_pending_cmd = GattPendingCmd::NONE;
      }
      CheckAndUpdateDisconnectedState();
    } break;
    case ASCS_CONNECTION_STATE_EVT: {
      AscsConnectionState *ascs_state =  (AscsConnectionState *) p_data;
      GattPendingData *gatt_pending_data = strm_mgr_->GetGattPendingData();
      if(ascs_state->state == GattState::DISCONNECTED) {
        // make all streams ASE state ot idle so that further processing
        // can happen
        gatt_pending_data->ascs_pending_cmd = GattPendingCmd::NONE;
        UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
        std::vector<UcastAudioStream *> *strms_list =
                                             audio_strms->GetAllStreams();

        for (auto it = strms_list->begin(); it != strms_list->end(); it++) {

          (*it)->ase_state = ascs::ASE_STATE_IDLE;
          (*it)->ase_pending_cmd = AscsPendingCmd::NONE;
          (*it)->overall_state = StreamTracker::kStateIdle;
          ContinueDisconnection(*it);
        }
      }
      CheckAndUpdateDisconnectedState();
    } break;
    case ASCS_ASE_STATE_EVT: {  // to handle remote driven operations

      // check for state releasing
      // based on prev state do accordingly
      AscsState *ascs =  ((AscsState *) p_data);

      uint8_t ase_id = ascs->ase_params.ase_id;

      // check if current stream tracker is interested in this ASE update
      if(int_strm_trackers_.FindByAseId(ase_id)
                                 == nullptr) {
        LOG(WARNING) << __func__  << "Not intended for this tracker";
        break;
      }

      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
      UcastAudioStream *stream = audio_strms->FindByAseId(ase_id);

      if(stream == nullptr) {
        break;
      } else {
        stream->ase_state = ascs->ase_params.ase_state;
        stream->ase_params = ascs->ase_params;
      }

      if(ascs->ase_params.ase_state == ascs::ASE_STATE_RELEASING) {
        // find out the stream for the given ase id

        LOG(WARNING) << __func__  << " stream size " << loghex(audio_strms->size());
        LOG(WARNING) << __func__  << " ase id " << loghex(ase_id);
        LOG(WARNING) << __func__  << " stream " << stream;
        stream->ase_pending_cmd = AscsPendingCmd::NONE;
        ContinueDisconnection(stream);

      } else if( ascs->ase_params.ase_state ==
                                    ascs::ASE_STATE_CODEC_CONFIGURED) {
        // check if this is a codec config notification due to codec config
        // issued during connecting state
        if((tracker_.PreviousStateId() == StreamTracker::kStateConnecting ||
            tracker_.PreviousStateId() == StreamTracker::kStateReconfiguring) &&
           stream->ase_pending_cmd == AscsPendingCmd::CODEC_CONFIG_ISSUED &&
           stream->ase_state == ascs::ASE_STATE_CODEC_CONFIGURED) {
          // mark int conn state as codec configured and issue release command
          std::vector<AseReleaseOp> ase_ops;
          AscsClient *ascs_client = strm_mgr_->GetAscsClient();
          AseReleaseOp release_op = {
                              .ase_id = stream->ase_id
          };
          ase_ops.push_back(release_op);
          stream->ase_pending_cmd = AscsPendingCmd::RELEASE_ISSUED;
          ascs_client->Release(ASCS_CLIENT_ID,
                       strm_mgr_->GetAddress(), ase_ops);
          break; // break the switch case
        } else {
          stream->ase_pending_cmd = AscsPendingCmd::NONE;
          stream->overall_state = StreamTracker::kStateIdle;
          ContinueDisconnection(stream);
          CheckAndUpdateDisconnectedState();
        }
      } else if(ascs->ase_params.ase_state == ascs::ASE_STATE_IDLE) {
        // check for all trackers moved to idle and
        // CIG state is idle if so update it as streams are disconnected
        stream->ase_pending_cmd = AscsPendingCmd::NONE;
        stream->overall_state = StreamTracker::kStateIdle;
        ContinueDisconnection(stream);
        CheckAndUpdateDisconnectedState();
      }
    } break;

    case ASCS_ASE_OP_FAILED_EVT: {
      AscsOpFailed *ascs_op =  ((AscsOpFailed *) p_data);
      std::vector<ascs::AseOpStatus> *ase_list = &ascs_op->ase_list;
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();

      if(ascs_op->ase_op_id == ascs::AseOpId::RELEASE) {
        // treat it like internal failure
        for (auto i = ase_list->begin(); i != ase_list->end();i++) {
          UcastAudioStream *stream = audio_strms->FindByAseId((i)->ase_id);
          if(stream) {
            stream->ase_state = ascs::ASE_STATE_IDLE;
            stream->ase_pending_cmd = AscsPendingCmd::NONE;
            stream->overall_state = StreamTracker::kStateIdle;
            ContinueDisconnection(stream);
          }
        }
        CheckAndUpdateDisconnectedState();
      }
    } break;

    case CIS_GROUP_STATE_EVT: {
      // check if the associated CIG state is created
      // if so go for QOS config operation
      CisGroupState *data = ((CisGroupState *) p_data);

      // check if current stream tracker is interested in this CIG update
      std::vector<IntStrmTracker *> int_trackers =
                            int_strm_trackers_.FindByCigId(data->cig_id);
      if(int_trackers.empty()) {
        LOG(WARNING) << __func__  << "Not intended for this tracker";
        break;
      }

      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
      if(data->state == CigState::CREATED) {
        for (auto i = int_trackers.begin(); i != int_trackers.end();i++) {
          UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);

          // check if this is a CIG created event due to CIG create
          // issued during connecting state
          ContinueDisconnection(stream);
        }
        CheckAndUpdateDisconnectedState();

      } else if(data->state == CigState::IDLE) {
        for (auto i = int_trackers.begin(); i != int_trackers.end();i++) {
          UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
          stream->cig_state = CigState::INVALID;
          stream->cis_state = CisState::INVALID;
          stream->cis_pending_cmd = CisPendingCmd::NONE;
        }
        CheckAndUpdateDisconnectedState();
      }
    } break;
    case CIS_STATE_EVT: {
      CisStreamState *data = (CisStreamState *) p_data;
      UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
      // check if current stream tracker is interested in this CIG update
      std::vector<IntStrmTracker *> int_trackers =
                   int_strm_trackers_.FindByCisId(data->cig_id, data->cis_id);
      if(int_trackers.empty()) {
        LOG(WARNING) << __func__  << "Not intended for this tracker";
        break;
      }

      // go for CIS destroy or CIG removal based on CIS state
      if(data->state == CisState::ESTABLISHED) {

        if(data->direction & cis::DIR_TO_AIR) {
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_TO_AIR);

          stream->cis_state = data->state;
          stream->cis_pending_cmd = CisPendingCmd::NONE;
          ContinueDisconnection(stream);
        }

        if(data->direction & cis::DIR_FROM_AIR) {
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_FROM_AIR);

          stream->cis_state = data->state;
          stream->cis_pending_cmd = CisPendingCmd::NONE;
          ContinueDisconnection(stream);
        }

      } else if(data->state == CisState::READY) {
        if(data->direction & cis::DIR_TO_AIR) {
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_TO_AIR);

          stream->cis_state = data->state;
          stream->cis_pending_cmd = CisPendingCmd::NONE;
          ContinueDisconnection(stream);
        }

        if(data->direction & cis::DIR_FROM_AIR) {
          UcastAudioStream *stream = audio_strms->FindByCisIdAndDir
                                     (data->cig_id, data->cis_id,
                                      cis::DIR_FROM_AIR);

          stream->cis_state = data->state;
          stream->cis_pending_cmd = CisPendingCmd::NONE;
          ContinueDisconnection(stream);
        }
        CheckAndUpdateDisconnectedState();
      }
    } break;

    case BAP_TIME_OUT_EVT: {
      BapTimeout* timeout = static_cast <BapTimeout *> (p_data);
      if (timeout == nullptr) {
        LOG(INFO) << __func__ << ": timeout data null, return ";
        break;
      }

      int stream_tracker_id = timeout->transition_state;
      LOG(INFO) << __func__ << ": stream_tracker_ID: " << stream_tracker_id
                << ", timeout reason: " << static_cast<int>(timeout->reason);

      std::vector<IntStrmTracker *> *int_trackers =
                            int_strm_trackers_.GetTrackerList();
      if (timeout->reason == TimeoutReason::STATE_TRANSITION) {
        UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
        for (auto i = int_trackers->begin(); i != int_trackers->end();i++) {
          UcastAudioStream *stream = audio_strms->FindByAseId((*i)->ase_id);
          if(stream) {
            stream->ase_state = ascs::ASE_STATE_IDLE;
            stream->ase_pending_cmd = AscsPendingCmd::NONE;
            stream->overall_state = StreamTracker::kStateIdle;
            ContinueDisconnection(stream);
          }
        }
        CheckAndUpdateDisconnectedState();
      }
    } break;
    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}

void StreamTracker::StateReconfiguring::OnEnter() {
  LOG(INFO) << "StreamTracker State: Reconfiguring";
  UcastClientCallbacks* callbacks = strm_mgr_->GetUclientCbacks();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  std::vector<StreamStateInfo> strms;
  std::vector<StreamReconfig> *reconfig_streams = tracker_.GetReconfStreams();
  LOG(WARNING) << __func__  << ": size: " << reconfig_streams->size();
  StreamControlType control_type = tracker_.GetControlType();

  if(control_type != StreamControlType::Reconfig) return;

  for (auto it = reconfig_streams->begin();
                       it != reconfig_streams->end();) {
    StreamStateInfo state;
    state.stream_type = it->stream_type;
    state.stream_state = StreamState::RECONFIGURING;
    strms.push_back(state);
    StreamContext *context = contexts->FindOrAddByType(it->stream_type);
    context->stream_state = StreamState::RECONFIGURING;
    std::vector<CodecQosConfig> codec_qos_config = it->codec_qos_config_pair;

    int_strm_trackers_.FindOrAddBytrackerType(it->stream_type,
                           context->ase_id,
                           codec_qos_config[0].qos_config.ascs_config.cig_id,
                           codec_qos_config[0].qos_config.ascs_config.cis_id,
                           codec_qos_config[0].codec_config,
                           codec_qos_config[0].qos_config);
    it++;
  }
  callbacks->OnStreamState(strm_mgr_->GetAddress(), strms);

  TimeoutReason reason = TimeoutReason::STATE_TRANSITION;
  state_transition_timer = tracker_.SetTimer("StateReconfiguringTimer",
            &timeout, reason, ((reconfig_streams->size()) *
            (static_cast<uint64_t>(TimeoutVal::ReconfiguringTimeout))));
  if (state_transition_timer == nullptr) {
    LOG(ERROR) << __func__  << ": state_transition_timer: Alarm not allocated.";
    return;
  }
}

void StreamTracker::StateReconfiguring::OnExit() {
  LOG(INFO) << __func__ <<": StateReconfiguring";
  tracker_.ClearTimer(state_transition_timer, "StateReconfiguringTimer");
}

bool StreamTracker::StateReconfiguring::ProcessEvent(uint32_t event, void* p_data) {
  LOG(ERROR) <<__func__  <<": state: " <<tracker_.StateId()
                         <<", event: " <<loghex(event);

  std::vector<StreamReconfig> *reconf_streams = tracker_.GetReconfStreams();
  StreamContexts *contexts = strm_mgr_->GetStreamContexts();
  uint8_t num_reconf_streams = 0;
  if(reconf_streams) {
     num_reconf_streams = reconf_streams->size();
  }
  UcastAudioStreams *audio_strms = strm_mgr_->GetAudioStreams();
  AscsClient *ascs_client = strm_mgr_->GetAscsClient();

  switch (event) {
    case BAP_DISCONNECT_REQ_EVT: {
      tracker_.HandleDisconnect(p_data, StreamTracker::kStateReconfiguring);
    } break;
    case PACS_DISCOVERY_RES_EVT: {
      PacsDiscovery pacs_discovery_ =  *((PacsDiscovery *) p_data);
      GattState ascs_state = strm_mgr_->GetAscsState();
      // check the status
      if(pacs_discovery_.status) {
        // send the BAP callback as connected as discovery failed
        // during reconfiguring
        tracker_.TransitionTo(StreamTracker::kStateConnected);
        return false;
      }

      tracker_.UpdatePacsDiscovery(pacs_discovery_);

      // check if supported audio contexts has required contexts
      for (auto it = reconf_streams->begin();
                           it != reconf_streams->end();) {
        bool context_supported = false;
        StreamType stream = it->stream_type;
        if(stream.direction == ASE_DIRECTION_SINK) {
          if(stream.audio_context & pacs_discovery_.supported_contexts) {
            context_supported = true;
          }
        } else if(stream.direction == ASE_DIRECTION_SRC) {
          if((static_cast<uint64_t>(stream.audio_context) << 16) &
               pacs_discovery_.supported_contexts) {
            context_supported = true;
          }
        }
        if(context_supported) {
          it++;
        } else {
          it = reconf_streams->erase(it);
          // TODO to update the disconnected callback
        }
      }

      if(reconf_streams->empty()) {
        LOG(ERROR) << __func__  << " No Matching Sup Contexts found";
        LOG(ERROR) << __func__  << " Moving back to Connected state";
        tracker_.TransitionTo(StreamTracker::kStateConnected);
        break;
      }

      // if not present send the BAP callback as disconnected
      // compare the codec configs from upper layer to remote dev
      // sink or src PACS records/capabilities.

      for (uint8_t i = 0; i < num_reconf_streams ; i++) {
        StreamReconfig reconf_stream = reconf_streams->at(i);
        // TODO for now will pick directly first set of Codec and QOS configs

        uint8_t index = tracker_.ChooseBestCodec(reconf_stream.stream_type,
                                             &reconf_stream.codec_qos_config_pair,
                                             &pacs_discovery_);
        if(index != 0XFF) {
          CodecQosConfig entry = reconf_stream.codec_qos_config_pair.at(index);
          StreamContext *context = contexts->FindOrAddByType(
                                             reconf_stream.stream_type);
          UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
          CodecConfig codec_config = entry.codec_config;
          QosConfig qos_config = entry.qos_config;
          context->codec_config = codec_config;
          context->req_qos_config = qos_config;
          stream->cig_id = context->cig_id = qos_config.ascs_config.cig_id;
          stream->cis_id = context->cis_id = qos_config.ascs_config.cis_id;
          stream->codec_config = codec_config;
          stream->req_qos_config = qos_config;
          stream->qos_config = qos_config;
          LOG(WARNING) << __func__  << " Matching Codec found";
        } else {
          LOG(ERROR) << __func__  << " Matching Codec not found";
        }
      }

      if(ascs_state == GattState::CONNECTED) {
        LOG(WARNING) << __func__  << "going for ASCS codec config" ;
        // now send the ASCS codec config
        std::vector<AseCodecConfigOp> ase_ops;
        for (auto it = reconf_streams->begin();
                             it != reconf_streams->end(); it++) {
          StreamContext *context = contexts->FindOrAddByType(it->stream_type);
          UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
          tracker_.PrepareCodecConfigPayload(&ase_ops, stream);
        }

        if(!ase_ops.empty()) {
          ascs_client->CodecConfig(ASCS_CLIENT_ID,
                       strm_mgr_->GetAddress(), ase_ops);
        }

        // update the states to connecting or other internal states
        for (auto it = reconf_streams->begin();
                             it != reconf_streams->end(); it++) {
          StreamContext *context = contexts->FindOrAddByType(it->stream_type);
          UcastAudioStream *stream = audio_strms->FindByAseId(context->ase_id);
          stream->ase_pending_cmd = AscsPendingCmd::CODEC_CONFIG_ISSUED;
          stream->overall_state = kStateReconfiguring;
        }
      }
    } break;

    case ASCS_ASE_STATE_EVT: {
      tracker_.HandleAseStateEvent(p_data, StreamControlType::Reconfig,
                                   &int_strm_trackers_);
    } break;

    case ASCS_ASE_OP_FAILED_EVT: {
      tracker_.HandleAseOpFailedEvent(p_data);
    } break;

    case CIS_GROUP_STATE_EVT: {
      tracker_.HandleCigStateEvent(event, p_data, &int_strm_trackers_);
    } break;

    case PACS_CONNECTION_STATE_EVT: {
      tracker_.HandlePacsConnectionEvent(p_data);
    } break;

    case ASCS_CONNECTION_STATE_EVT: {
      tracker_.HandleAscsConnectionEvent(p_data);
    } break;

    case BAP_TIME_OUT_EVT: {
      tracker_.OnTimeout(p_data);
    } break;

    default:
      LOG(WARNING) << __func__ << "unhandled event" << loghex(event);
      break;
  }
  return true;
}

}  // namespace ucast
}  // namespace bap
}  // namespace bluetooth
