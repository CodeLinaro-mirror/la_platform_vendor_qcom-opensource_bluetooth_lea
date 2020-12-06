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

namespace bluetooth {
namespace bap {
namespace ucast {

using namespace std;
using bluetooth::bap::ucast::UstreamManagers;
using bluetooth::bap::ucast::UstreamManager;

StreamContext *StreamContexts::FindByType(StreamType stream_type) {
  auto iter = std::find_if(strm_contexts.begin(), strm_contexts.end(),
                       [&stream_type](StreamContext *context) {
                       return ((context->stream_type.type == stream_type.type)
                            && (context->stream_type.direction ==
                                stream_type.direction));
                       });

  if (iter == strm_contexts.end()) {
    return nullptr;
  } else {
    return (*iter);
  }
}

StreamContext *StreamContexts::FindOrAddByType(StreamType stream_type) {
  auto iter = std::find_if(strm_contexts.begin(), strm_contexts.end(),
                       [&stream_type](StreamContext *context) {
                       return ((context->stream_type.type == stream_type.type) &&
                               (context->stream_type.direction ==
                                stream_type.direction));
                       });

  if (iter == strm_contexts.end()) {
    StreamContext *context = new StreamContext(stream_type);
    strm_contexts.push_back(context);
    return context;
  } else {
    return (*iter);
  }
}

void StreamContexts::Remove(StreamType stream_type) {
  for (auto it = strm_contexts.begin(); it != strm_contexts.end();) {
    if (((*it)->stream_type.type = stream_type.type) &&
        ((*it)->stream_type.direction = stream_type.direction)) {
      delete(*it);
      it = strm_contexts.erase(it);
    } else {
      it++;
    }
  }
}

bool StreamContexts::IsAseAttached(StreamType stream_type) {
  return false;

}

StreamContext* StreamContexts::FindByAseId(uint16_t ase_id) {
  auto iter = std::find_if(strm_contexts.begin(), strm_contexts.end(),
                       [&ase_id](StreamContext *context) {
                       return (context->ase_id == ase_id);
                       });

  if (iter == strm_contexts.end()) {
    return nullptr;
  } else {
    return (*iter);
  }
}

StreamTracker* StreamTrackers::FindOrAddByType(int init_state_id,
                     UstreamManager *strm_mgr,
                     std::vector<StreamConnect> *connect_streams,
                     std::vector<StreamReconfig> *reconfig_streams,
                     std::vector<StreamType> *streams,
                     StreamControlType ops_type) {
  bool found = false;
  auto iter = stream_trackers.begin();
  while (iter != stream_trackers.end() && !found) {
    if((*iter)->GetControlType()  == ops_type) {
      if(ops_type == StreamControlType::Connect) {
        // compare connection streams
        std::vector<StreamConnect> *conn_strms = (*iter)->GetConnStreams();
        if(conn_strms->size() == connect_streams->size()) {
          uint8_t len = connect_streams->size();
          for (uint8_t i = 0; i < len ; i++) {
            StreamConnect src = conn_strms->at(i);
            StreamConnect dst = connect_streams->at(i);
            if((src.stream_type.type == dst.stream_type.type) &&
               (src.stream_type.direction == dst.stream_type.direction)) {
              LOG(WARNING) << __func__ << " StreamConnect found";
              found = true;
              break;
            }
          }
        }
      } else if(ops_type == StreamControlType::Reconfig) {
        // compare connection streams
        std::vector<StreamReconfig> *reconf_strms = (*iter)->GetReconfStreams();
        if(reconf_strms->size() == reconfig_streams->size()) {
          uint8_t len = reconfig_streams->size();
          for (uint8_t i = 0; i < len ; i++) {
            StreamReconfig src = reconf_strms->at(i);
            StreamReconfig dst = reconfig_streams->at(i);
            if((src.stream_type.type == dst.stream_type.type) &&
               (src.stream_type.direction == dst.stream_type.direction)) {
              LOG(WARNING) << __func__ << " StreamReconfig found";
              found = true;
              break;
            }
          }
        }
      } else if(ops_type != StreamControlType::None) {
        // compare connection streams
        std::vector<StreamType> *strms = (*iter)->GetStreams();
        if(strms->size() == streams->size()) {
          uint8_t len = streams->size();
          for (uint8_t i = 0; i < len ; i++) {
            StreamType src = strms->at(i);
            StreamType dst = streams->at(i);
            if((src.type == dst.type) &&
               (src.direction == dst.direction)) {
              LOG(WARNING) << __func__ << " StreamType found";
              found = true;
              break;
            }
          }
        }
      }
    }
    iter++;
  }

  if (iter == stream_trackers.end()) {
    StreamTracker *tracker =  new StreamTracker(init_state_id, strm_mgr,
                                   connect_streams, reconfig_streams,
                                   streams, ops_type);
    stream_trackers.push_back(tracker);
    return tracker;
  } else {
    return (*iter);
  }
}

bool StreamTrackers::Remove(std::vector<StreamType> streams,
            StreamControlType ops_type) {
  return true;
}

std::vector<StreamTracker *> StreamTrackers::GetTrackersByStates(
                                   std::vector<int> *state_ids) {
  vector<StreamTracker *> trackers;
  for (auto i = stream_trackers.begin();
                       i != stream_trackers.end();i++) {
    for (auto j = state_ids->begin();
                    j != state_ids->end();j++) {
      if((*i)->StateId()  == *j) {
        LOG(WARNING) << __func__ << " tracker found";
        trackers.push_back(*i);
      }
    }
  }
  return trackers;
}

void StreamTrackers::RemoveByStates(std::vector<int> state_ids) {
  for (auto i = stream_trackers.begin();
                       i != stream_trackers.end();) {
    bool found = false;
    for (auto j = state_ids.begin();
                    j != state_ids.end();j++) {
      if((*i)->StateId()  == *j) {
        LOG(WARNING) << __func__ << " tracker found";
        found = true;
        break;
      }
    }
    if(found) {
      delete(*i);
      i = stream_trackers.erase(i);
    } else {
      i++;
    }
  }
}

StreamTracker *StreamTrackers::FindByStreamsType(std::vector<StreamType> *streams) {
  bool found = false;
  auto iter = stream_trackers.begin();
  while (iter != stream_trackers.end()) {
    if((*iter)->GetControlType() == StreamControlType::Connect) {
      // compare connection streams
      std::vector<StreamConnect> *conn_strms = (*iter)->GetConnStreams();
      if(conn_strms->size() == streams->size()) {
        uint8_t len = streams->size();
        for (uint8_t i = 0; i < len ; i++) {
          StreamConnect src = conn_strms->at(i);
          StreamType dst = streams->at(i);
          if((src.stream_type.type == dst.type) &&
             (src.stream_type.direction == dst.direction)) {
            LOG(WARNING) << __func__ << " StreamConnect found";
            found = true;
            break;
          }
        }
      }
    } else if((*iter)->GetControlType() == StreamControlType::Reconfig) {
      // compare connection streams
      std::vector<StreamReconfig> *reconf_strms = (*iter)->GetReconfStreams();
      if(reconf_strms->size() == streams->size()) {
        uint8_t len = streams->size();
        for (uint8_t i = 0; i < len ; i++) {
          StreamReconfig src = reconf_strms->at(i);
          StreamType dst = streams->at(i);
          if((src.stream_type.type == dst.type) &&
             (src.stream_type.direction == dst.direction)) {
            LOG(WARNING) << __func__ << " StreamReconfig found";
            found = true;
            break;
          }
        }
      }
    } else if((*iter)->GetControlType() != StreamControlType::None) {
      // compare connection streams
      std::vector<StreamType> *strms = (*iter)->GetStreams();
      if(strms->size() == streams->size()) {
        uint8_t len = streams->size();
        for (uint8_t i = 0; i < len ; i++) {
          StreamType src = strms->at(i);
          StreamType dst = streams->at(i);
          if((src.type == dst.type) &&
             (src.direction == dst.direction)) {
            LOG(WARNING) << __func__ << " StreamType found";
            found = true;
            break;
          }
        }
      }
    }
    if(found) break;
    iter++;
  }

  if (iter == stream_trackers.end()) {
    return nullptr;
  } else {
    return (*iter);
  }
}

bool StreamTrackers::ChangeOpType( StreamType stream_type,
                   StreamControlType new_ops_type) {
  return true;
}

bool StreamTrackers::IsStreamTrackerValid(StreamTracker* tracker,
                                           std::vector<int> *state_ids) {
  vector<StreamTracker *> trackers_ = GetTrackersByStates(state_ids);
  LOG(WARNING) << __func__;
  if(trackers_.empty()) return false;

  for (auto it = trackers_.begin(); it != trackers_.end();) {
    if ((*it) == tracker) {
      LOG(WARNING) << __func__ <<": Cached Tracker is valid";
      return true;
    }
    it++;
  }
  return false;
}

bool UstreamManager::PushEventToTracker(uint32_t event, void *p_data,
                                        std::vector<int> *state_ids) {
  vector<StreamTracker *> trackers = stream_trackers.GetTrackersByStates(
                                                    state_ids);
  if(trackers.empty()) return false;

  for (auto it = trackers.begin(); it != trackers.end();) {
    (*it)->ProcessEvent(event, p_data);
    LOG(WARNING) << __func__;
    it++;
  }
  return true;
}

void UstreamManager::ProcessEvent(uint32_t event, void *p_data) {
  LOG(WARNING) << __func__  <<": event: " << loghex(event)
                            <<", p_data: " << p_data
                            <<", bt_add: " << GetAddress();

  std::vector<int> stable_state_ids = { StreamTracker::kStateConnected,
                                        StreamTracker::kStateStreaming,
                                        StreamTracker::kStateIdle};

  std::vector<int> transient_state_ids = { StreamTracker::kStateConnecting,
                                           StreamTracker::kStateReconfiguring,
                                           StreamTracker::kStateDisconnecting,
                                           StreamTracker::kStateStarting,
                                           StreamTracker::kStateStopping };
  StreamContexts *contexts = GetStreamContexts();

  switch (event) {

    case BAP_CONNECT_REQ_EVT: {
      BapConnect *evt_data = (BapConnect *) p_data;
      std::vector<StreamConnect> conn_streams = evt_data->streams;
      LOG(WARNING) << __func__  << ": size: " << conn_streams.size();

      for (auto it = conn_streams.begin(); it != conn_streams.end();) {
        StreamContext *context = contexts->FindOrAddByType(it->stream_type);
        if(context && context->stream_state != StreamState::DISCONNECTED) {
          LOG(WARNING) << __func__  << ": Stream is not in disconnected state";
          it = conn_streams.erase(it);
        } else {
          it++;
        }
      }

      if(!conn_streams.size()) {
        LOG(ERROR) << __func__  << ": All streams are not in disconnected state";
        break;
      }

      // validate the combinations media Tx or voice TX|RX
      StreamTracker *tracker = stream_trackers.FindOrAddByType(
                            StreamTracker::kStateIdle,
                            this, &conn_streams, nullptr, nullptr,
                            StreamControlType::Connect);

      if(tracker) {
        tracker->Start();
        LOG(WARNING) << __func__  << ": ProcessEvent ";
        tracker->ProcessEvent(event, p_data);
      }
    } break;

    case BAP_DISCONNECT_REQ_EVT: {
      BapDisconnect *evt_data = (BapDisconnect *) p_data;
      std::vector<StreamType> disc_streams = evt_data->streams;

      for (auto it = disc_streams.begin(); it != disc_streams.end();) {
        StreamContext *context = contexts->FindOrAddByType(*it);
        if(!context || context->stream_state == StreamState::DISCONNECTED) {
          LOG(WARNING) << __func__  << " Stream is already disconnected";
          it = disc_streams.erase(it);
        } else {
          it++;
        }
      }

      if(!disc_streams.size()) {
        LOG(ERROR) << __func__  << " All streams are already disconnected";
        break;
      }
      // check the first entry's stream type and direction
      StreamType strm_type = disc_streams.at(0);
      UcastAudioStreams *audio_strms = GetAudioStreams();
      UcastAudioStream *audio_stream = audio_strms->FindByStreamType(
                               strm_type.type, strm_type.direction);

      LOG(WARNING) << __func__  << " size " << disc_streams.size();

      // validate the combinations media Tx or voice TX|RX
      StreamTracker *tracker = stream_trackers.FindByStreamsType(
                                                      &disc_streams);

      // check if all streams disconnection or subset of streams
      // create the new tracker
      if(tracker == nullptr) {
        int state = StreamTracker::kStateIdle;
        if(audio_stream) {
          state = audio_stream->overall_state;
        }
        StreamTracker *tracker = stream_trackers.FindOrAddByType(
                            state,
                            this, nullptr, nullptr, &disc_streams,
                            StreamControlType::Disconnect);
        tracker->Start();
        tracker->ProcessEvent(event, p_data);
      } else {
        tracker->ProcessEvent(event, p_data);
      }
    } break;

    case BAP_START_REQ_EVT: {
      BapStart *evt_data = (BapStart *) p_data;
      std::vector<StreamType> start_streams = evt_data->streams;
      LOG(WARNING) << __func__  << " size " << start_streams.size();

      for (auto it = start_streams.begin(); it != start_streams.end();) {
        StreamContext *context = contexts->FindOrAddByType(*it);
        if(!context || context->stream_state != StreamState::CONNECTED) {
          LOG(WARNING) << __func__  << " Stream is not in connected state";
          it = start_streams.erase(it);
        } else {
          it++;
        }
      }

      if(!start_streams.size()) {
        LOG(WARNING) << __func__  << " Not eligible for stream start";
        break;
      }

      // validate the combinations media Tx or voice TX|RX
      StreamTracker *tracker = stream_trackers.FindByStreamsType(
                                                      &start_streams);
      // create new tracker
      if(tracker == nullptr) {
        StreamTracker *tracker = stream_trackers.FindOrAddByType(
          StreamTracker::kStateConnected,
          this, nullptr, nullptr, &start_streams,
          StreamControlType::Start);
        tracker->Start();
        tracker->ProcessEvent(event, p_data);
      } else {
        tracker->ProcessEvent(event, p_data);
      }
    } break;

    case BAP_STOP_REQ_EVT: {
      BapStop *evt_data = (BapStop *) p_data;
      std::vector<StreamType> stop_streams = evt_data->streams;
      LOG(WARNING) << __func__  << " size " << stop_streams.size();

      for (auto it = stop_streams.begin(); it != stop_streams.end();) {
        StreamContext *context = contexts->FindOrAddByType(*it);
        if(!context || (context->stream_state != StreamState::STREAMING &&
                       context->stream_state != StreamState::STARTING)) {
          LOG(WARNING) << __func__  << " Stream is not in streaming state";
          it = stop_streams.erase(it);
        } else {
          it++;
        }
      }

      if(!stop_streams.size()) {
        LOG(WARNING) << __func__  << " Not eligible for stream stop";
        break;
      }

      StreamTracker *tracker = stream_trackers.FindByStreamsType(
                                                      &stop_streams);
      // create the new tracker
      if(tracker == nullptr) {
        // validate the combinations media Tx or voice TX|RX
        StreamTracker *tracker = stream_trackers.FindOrAddByType(
                              StreamTracker::kStateStreaming,
                              this, nullptr, nullptr, &stop_streams,
                              StreamControlType::Stop);
        tracker->Start();
        tracker->ProcessEvent(event, p_data);
      } else {
        tracker->ProcessEvent(event, p_data);
      }
    } break;

    case BAP_RECONFIG_REQ_EVT: {
      BapReconfig *evt_data = (BapReconfig *) p_data;
      std::vector<StreamReconfig> reconf_streams = evt_data->streams;
      std::vector<StreamType> streams;

      for (auto it = reconf_streams.begin(); it != reconf_streams.end();) {
        StreamContext *context = contexts->FindOrAddByType(it->stream_type);
        if(!context || context->stream_state != StreamState::CONNECTED) {
          LOG(WARNING) << __func__  << " Stream is not in Connected state";
          it = reconf_streams.erase(it);
        } else {
          it++;
        }
      }

      if(!reconf_streams.size()) {
        LOG(WARNING) << __func__  << " All streams are not connected";
        break;
      }

      for (auto it = reconf_streams.begin();
                           it != reconf_streams.end(); it++) {
        StreamType type = it->stream_type;
        streams.push_back(type);
      }

      LOG(WARNING) << __func__  << " size " << streams.size();

      StreamTracker *tracker = stream_trackers.FindByStreamsType(
                                                  &streams);
      // create the new tracker
      if(tracker == nullptr) {
        // validate the combinations media Tx or voice TX|RX
        StreamTracker *tracker = stream_trackers.FindOrAddByType(
                              StreamTracker::kStateConnected,
                              this, nullptr, &reconf_streams, nullptr,
                              StreamControlType::Reconfig);
        tracker->Start();
        tracker->ProcessEvent(event, p_data);
      } else {
        tracker->ProcessEvent(event, p_data);
      }
    } break;

    case PACS_CONNECTION_STATE_EVT: {
      PacsConnectionState *pacs_state =  (PacsConnectionState *) p_data;
      UpdatePacsState(pacs_state->state);
      int state = StreamTracker::kStateIdle;
      if(PushEventToTracker(event, p_data, &transient_state_ids)) {
        break;
      } else {
        UcastAudioStreams *audio_strms = GetAudioStreams();
        std::vector<UcastAudioStream *> *strms_list =
                                         audio_strms->GetAllStreams();

        std::vector<StreamType> streams;

        for (auto it = strms_list->begin(); it != strms_list->end(); it++) {
          StreamType type =
                            {.type = (*it)->audio_context,
                             .direction = (*it)->direction
                            };
          if((*it)->overall_state != StreamTracker::kStateIdle) {
            streams.push_back(type);
            state = (*it)->overall_state;
          }
        }

        StreamTracker *tracker = stream_trackers.FindByStreamsType(
                                                        &streams);
        // create the new tracker
        if(tracker == nullptr) {
          // validate the combinations media Tx or voice TX|RX
          StreamTracker *tracker = stream_trackers.FindOrAddByType(
                                state,
                                this, nullptr, nullptr, &streams,
                                StreamControlType::Disconnect);
          tracker->Start();
          tracker->ProcessEvent(event, p_data);
        } else {
          tracker->ProcessEvent(event, p_data);
        }
      }
    } break;

    case PACS_AUDIO_CONTEXT_RES_EVT: {
      // update the same event to upper layers also
      PacsAvailableContexts *contexts = (PacsAvailableContexts *) p_data;
      ucl_callbacks->OnStreamAvailable(
                          address,
                          (contexts->available_contexts >> 16),
                          (contexts->available_contexts & 0xFFFF));
      std::vector<int> state_ids = { StreamTracker::kStateStarting };
      PushEventToTracker(event, p_data, &state_ids);
    } break;

    case PACS_DISCOVERY_RES_EVT:
    case ASCS_DISCOVERY_RES_EVT: {
      // validate the combinations media Tx or voice TX|RX
      std::vector<int> state_ids = { StreamTracker::kStateConnecting,
                                     StreamTracker::kStateReconfiguring };
      PushEventToTracker(event, p_data, &state_ids);
    } break;

    case ASCS_CONNECTION_STATE_EVT: {
      AscsConnectionState *ascs_state =  (AscsConnectionState *) p_data;
      UpdateAscsState(ascs_state->state);
      PushEventToTracker(event, p_data, &transient_state_ids);
    } break;

    case ASCS_ASE_OP_FAILED_EVT: {
      if(PushEventToTracker(event, p_data, &transient_state_ids)) {
        break;
      }
    } break;

    case ASCS_ASE_STATE_EVT: {
      if(PushEventToTracker(event, p_data, &transient_state_ids)) {
        break;
      }
      // create strm trackers based on ase ID and push it to
      // newly created tracker.
      // TODO Handle Releasing , disabling, codec configured states
      // initiated from remote device

      AscsState *ascs =  ((AscsState *) p_data);
      UcastAudioStream *audio_stream = nullptr;
      // find out the stream for the given ase id
      uint8_t ase_id = ascs->ase_params.ase_id;
      std::vector<StreamType> streams;
      int state = StreamTracker::kStateIdle;

      UcastAudioStreams *audio_strms = GetAudioStreams();
      audio_stream = audio_strms->FindByAseId(ase_id);
      if(audio_stream) {
        StreamType type = {
                           .type = audio_stream->audio_context,
                           .direction = audio_stream->direction
                          };
        streams.push_back(type);
        state = audio_stream->overall_state;
      }

      LOG(WARNING) << __func__  << " size " << streams.size();

      if (ascs->ase_params.ase_state == ascs::ASE_STATE_RELEASING) {

        StreamTracker *tracker = stream_trackers.FindOrAddByType(
                                 state,
                                 this, nullptr, nullptr, &streams,
                                 StreamControlType::Disconnect);
        tracker->Start();
        tracker->ProcessEvent(event, p_data);
      } else if (ascs->ase_params.ase_state == ascs::ASE_STATE_DISABLING) {

        StreamTracker *tracker = stream_trackers.FindOrAddByType(
                                 state,
                                 this, nullptr, nullptr, &streams,
                                 StreamControlType::Stop);
        tracker->Start();
        tracker->ProcessEvent(event, p_data);
      } else if (ascs->ase_params.ase_state ==
                                      ascs::ASE_STATE_CODEC_CONFIGURED) {
        // TODO reconfig from remote device
      }
    } break;

    case CIS_GROUP_STATE_EVT: {
      // validate the combinations media Tx or voice TX|RX
      std::vector<int> state_ids = { StreamTracker::kStateConnecting,
                                     StreamTracker::kStateReconfiguring,
                                     StreamTracker::kStateDisconnecting };
      PushEventToTracker(event, p_data, &state_ids);
    } break;

    case CIS_STATE_EVT: {
      CisStreamState *data = (CisStreamState *) p_data;

      if(PushEventToTracker(event, p_data, &transient_state_ids)) {
        break;
      }

      // find out the stream for the given ase id
      int state = StreamTracker::kStateIdle;
      std::vector<StreamType> streams;

      UcastAudioStreams *audio_strms = GetAudioStreams();
      std::vector<UcastAudioStream *> cis_streams = audio_strms->FindByCisId(
                                                 data->cig_id, data->cis_id);


      if(cis_streams.empty()) break;

      for (auto it = cis_streams.begin(); it != cis_streams.end(); it++) {
        StreamType type = {
                           .type = (*it)->audio_context,
                           .direction = (*it)->direction
                          };
        streams.push_back(type);
        state = (*it)->overall_state;
      }

      LOG(WARNING) << __func__  << " size " << streams.size();

      // create strm trackers based on CIS ID and push it to
      // newly created tracker.
      // CIS disconnected
      if(data->state == CisState::READY) {
        StreamTracker *tracker = stream_trackers.FindOrAddByType(
                                 state,
                                 this, nullptr, nullptr, &streams,
                                 StreamControlType::Stop);
        tracker->Start();
        tracker->ProcessEvent(event, p_data);
      }
    } break;

    case BAP_TIME_OUT_EVT: {
      BapTimeout* evt_data = (BapTimeout*) p_data;

      //Get Cached tracker and check if it is valid
      if (stream_trackers.IsStreamTrackerValid(evt_data->tracker,
                                                &transient_state_ids)) {
        PushEventToTracker(event, p_data, &transient_state_ids);
      } else {
        LOG(WARNING) << __func__  << ": Tracker is not valid ";
      }
    } break;

    default:
      break;
  }

  // look for all stream trackers which are moved to stable states
  // like connected, streaming, idle, and destroy those trackers here
  stream_trackers.RemoveByStates(stable_state_ids);
}

// TODO to introduce a queue for serializing the Audio stream establishment
UstreamManager* UstreamManagers::FindByAddress(const RawAddress& address) {
  auto iter = std::find_if(strm_mgrs.begin(), strm_mgrs.end(),
                       [&address](UstreamManager *strm_mgr) {
                          return strm_mgr->GetAddress() == address;
                       });

  return (iter == strm_mgrs.end()) ? nullptr : (*iter);
}

UstreamManager* UstreamManagers::FindorAddByAddress(const RawAddress& address,
                        PacsClient *pacs_client, uint16_t pacs_client_id,
                        AscsClient *ascs_client, CisInterface *cis_intf,
                        UcastClientCallbacks* ucl_callbacks,
                        BapAlarm *bap_alarm)  {
  auto iter = std::find_if(strm_mgrs.begin(), strm_mgrs.end(),
                       [&address](UstreamManager *strm_mgr) {
                          return strm_mgr->GetAddress() == address;
                       });

  if (iter == strm_mgrs.end()) {
    UstreamManager *strm_mgr = new UstreamManager(address, pacs_client,
                                   pacs_client_id, ascs_client, cis_intf,
                                   ucl_callbacks, bap_alarm);
    strm_mgrs.push_back(strm_mgr);
    auto it = std::find_if(strm_mgrs.begin(), strm_mgrs.end(),
                       [&address](UstreamManager *strm_mgr) {
                          return strm_mgr->GetAddress() == address;
                       });
    return (it == strm_mgrs.end()) ? nullptr : (*it);
  } else {
    return (*iter);
  }
}

std::vector<UstreamManager *> *UstreamManagers::GetAllManagers() {
  return &strm_mgrs;

}

void UstreamManagers::Remove(const RawAddress& address) {
  for (auto it = strm_mgrs.begin(); it != strm_mgrs.end();) {
    if ((*it)->GetAddress() == address) {
      delete(*it);
      it = strm_mgrs.erase(it);
    } else {
      it++;
    }
  }
}

}  // namespace ucast
}  // namespace bap
}  // namespace bluetooth
