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

#include "bta_closure_api.h"
#include "bta_bap_uclient_api.h"
#include "btif_common.h"
#include "btif_storage.h"
#include "osi/include/thread.h"
#include "btif_bap_codec_utils.h"

#include "osi/include/properties.h"

extern void do_in_bta_thread(const base::Location& from_here,
                             const base::Closure& task);
#include <base/bind.h>
#include <base/callback.h>
#include <base/location.h>
#include <base/logging.h>
#include <hardware/bluetooth.h>
#include <hardware/bt_pacs_client.h>
#include "btif/include/btif_bap_uclient.h"
#include "btif_bap_config.h"

using base::Bind;
using base::Unretained;
using bluetooth::bap::ucast::UcastClient;
using bluetooth::bap::pacs::CodecConfig;
using bluetooth::bap::pacs::ConnectionState;
using bluetooth::bap::ucast::UcastClientCallbacks;
using bluetooth::bap::ucast::UcastClientInterface;
using bluetooth::bap::ucast::StreamConnect;
using bluetooth::bap::ucast::StreamType;
using bluetooth::bap::ucast::StreamStateInfo;
using bluetooth::bap::ucast::StreamConfigInfo;
using bluetooth::bap::ucast::StreamReconfig;

using bluetooth::bap::pacs::CodecIndex;
using bluetooth::bap::pacs::CodecPriority;
using bluetooth::bap::pacs::CodecSampleRate;
using bluetooth::bap::pacs::CodecFrameDuration;
using bluetooth::bap::pacs::CodecChannelMode;
using bluetooth::bap::ucast::CodecQosConfig;
using bluetooth::bap::cis::CISConfig;

static thread_t *test_thread;
static UcastClientInterface* sUcastClientInterface = nullptr;
static RawAddress bap_bd_addr;

extern bluetooth::bap::pacs::PacsClientInterface* btif_pacs_client_get_interface();

class UcastClientCallbacksImpl : public UcastClientCallbacks {
 public:
  ~UcastClientCallbacksImpl() = default;
  void OnStreamState(const RawAddress &address,
                 std::vector<StreamStateInfo> streams_state_info) override {
    for (auto it = streams_state_info.begin();
                         it != streams_state_info.end(); it++) {
      LOG(WARNING) << __func__ << " stream type " << (it->stream_type.type);
      LOG(WARNING) << __func__ << " stream dir " << loghex(it->stream_type.direction);
      LOG(WARNING) << __func__ << " stream state " << static_cast<int> (it->stream_state);
    }
  }
  void OnStreamConfig(const RawAddress &address,
               std::vector<StreamConfigInfo> streams_config_info) override {
    LOG(WARNING) << __func__;
    for (auto it = streams_config_info.begin();
                         it != streams_config_info.end(); it++) {
      LOG(WARNING) << __func__ << " stream type " << (it->stream_type.type);
      LOG(WARNING) << __func__ << " stream dir " << loghex(it->stream_type.direction);
      LOG(WARNING) << __func__ << " location " << static_cast<int> (it->audio_location);
      btif_bap_add_record(address, REC_TYPE_CONFIGURATION,
                          it->stream_type.type,
                          static_cast<CodecDirection> (it->stream_type.direction),
                          &it->codec_config);

      std::vector<CodecConfig> cap_pac_records;

      btif_bap_get_records(address,
                                REC_TYPE_CAPABILITY,
                                bluetooth::bap::ucast::CONTENT_TYPE_MEDIA |
                                bluetooth::bap::ucast::CONTENT_TYPE_UNSPECIFIED,
                                static_cast<CodecDirection>
                                (it->stream_type.direction),
                                &cap_pac_records);

      LOG(WARNING) << __func__ << " cap len  to be 3" << (cap_pac_records.size());

      std::vector<CodecConfig> config_pac_records;
      btif_bap_get_records(address,
                                REC_TYPE_CONFIGURATION,
                                bluetooth::bap::ucast::CONTENT_TYPE_MEDIA,
                                static_cast<CodecDirection>
                                (it->stream_type.direction),
                                &config_pac_records);

      LOG(WARNING) << __func__ << " configs len to be 1" << (config_pac_records.size());

      btif_bap_remove_record_by_context (address, REC_TYPE_CONFIGURATION,
                          it->stream_type.type,
                          static_cast<CodecDirection>
                           (it->stream_type.direction));

      config_pac_records.clear();
      btif_bap_get_records(address,
                                REC_TYPE_CONFIGURATION,
                                bluetooth::bap::ucast::CONTENT_TYPE_MEDIA,
                                static_cast<CodecDirection>
                                (it->stream_type.direction),
                                &config_pac_records);

      LOG(WARNING) << __func__ << " configs len to be 0" << (config_pac_records.size());

#if 0
      btif_bap_remove_record_by_context (address, REC_TYPE_CAPABILITY,
                                bluetooth::bap::ucast::CONTENT_TYPE_MEDIA |
                                bluetooth::bap::ucast::CONTENT_TYPE_UNSPECIFIED,
                          static_cast<CodecDirection>
                           (it->stream_type.direction));

      cap_pac_records.clear();
      btif_bap_get_records(address,
                                REC_TYPE_CAPABILITY,
                                bluetooth::bap::ucast::CONTENT_TYPE_MEDIA |
                                bluetooth::bap::ucast::CONTENT_TYPE_UNSPECIFIED,
                                static_cast<CodecDirection>
                                (it->stream_type.direction),
                                &cap_pac_records);

      LOG(WARNING) << __func__ << " cap len to be 0" << (cap_pac_records.size());
#endif
    }
  }
  void OnStreamAvailable(const RawAddress &address,
                      uint16_t src_audio_contexts,
                      uint16_t sink_audio_contexts)  override {
    LOG(WARNING) << __func__;
  }
};

static UcastClientCallbacksImpl sUcastClientCallbacks;

static void event_test_bap_uclient(UNUSED_ATTR void* context) {
  LOG(INFO) << __func__ << " start " ;
  sUcastClientInterface = bluetooth::bap::ucast::btif_bap_uclient_get_interface();
  sUcastClientInterface->Init(&sUcastClientCallbacks);
  sleep(1);
#if 0
  StreamConnect conn_info;
  StreamConnect conn_info_2;
  CodecQosConfig codec_qos_config;
  codec_qos_config.codec_config.codec_type = CodecIndex::CODEC_INDEX_SOURCE_LC3;
  codec_qos_config.codec_config.codec_priority =
                                  CodecPriority::CODEC_PRIORITY_DEFAULT;
  codec_qos_config.codec_config.sample_rate =
                                  CodecSampleRate::CODEC_SAMPLE_RATE_48000;
  codec_qos_config.codec_config.channel_mode = CodecChannelMode::CODEC_CHANNEL_MODE_MONO;
  //Frame_Duration  ( 5th bye of codec specific 1 )
  // LC3_Blocks_Per_SDU ( 6th byte of codec specific 1 )
  codec_qos_config.codec_config.codec_specific_1 =  0x010100000000; // fd 10msec ( 0x01) & num block
s 1
  // Octets_Per_Codec_Frame ( 2 bytes - 155 bytes )  ( 5&6th bytes of codec specific 2 )
  codec_qos_config.codec_config.codec_specific_2 = 0x001E00000000;
  codec_qos_config.qos_config.cig_config = {
                                     .cig_id = 1,
                                     .cis_count = 2,
                                     .packing = 0x01, // interleaved
                                     .framing =  0x00, // unframed
                                     .max_tport_latency_m_to_s =  0x000a,
                                     .max_tport_latency_s_to_m = 0x000a,
                                     .sdu_interval_m_to_s = {0x10, 0x27, 0x00},
                                     .sdu_interval_s_to_m = {0x10, 0x27, 0x00}
                                    };
  CISConfig cis_config_1 = {
                                     .cis_id = 1,
                                     .max_sdu_m_to_s = 30,
                                     .max_sdu_s_to_m = 30,
                                     .phy_m_to_s = 0x02,
                                     .phy_s_to_m = 0x02,
                                     .rtn_m_to_s = 0x02,
                                     .rtn_s_to_m = 0x02
                                     };
  CISConfig cis_config_2 = {
                                     .cis_id = 2,
                                     .max_sdu_m_to_s = 30,
                                     .max_sdu_s_to_m = 30,
                                     .phy_m_to_s = 0x02,
                                     .phy_s_to_m = 0x02,
                                     .rtn_m_to_s = 0x02,
                                     .rtn_s_to_m = 0x02
                                     };
  codec_qos_config.qos_config.cis_configs.push_back(cis_config_1);
  codec_qos_config.qos_config.cis_configs.push_back(cis_config_2);
  codec_qos_config.qos_config.ascs_config =  {
                                     .cig_id = 1,
                                     .cis_id = 1,
                                     .bi_directional = false,
                                     .presentation_delay = {0x20, 0x4E, 0x00},
                                     .acquisition_delay = {0x00}
  };
  conn_info.stream_type.type = 0x0002;
  conn_info.stream_type.direction = bluetooth::bap::ucast::ASE_DIRECTION_SINK;
  conn_info.codec_qos_config_pair.push_back(codec_qos_config);
  // change cis id to 2 and keep the remaining params as it is
  codec_qos_config.qos_config.ascs_config.cis_id = 0x02;
  conn_info_2.stream_type.type = 0x0002;
  conn_info_2.stream_type.direction = bluetooth::bap::ucast::ASE_DIRECTION_SRC;
  conn_info_2.codec_qos_config_pair.push_back(codec_qos_config);
  std::vector<StreamConnect> streams;
  streams.push_back(conn_info);
  streams.push_back(conn_info_2);
  sUcastClientInterface->Connect( bap_bd_addr, true, streams);
  sleep(12);
  LOG(INFO) << __func__ << "going for stream start";
  StreamType type_1 = { .type = 0x0002,
                        .direction = bluetooth::bap::ucast::ASE_DIRECTION_SINK
                      };
  StreamType type_2 = { .type = 0x0002,
                        .direction = bluetooth::bap::ucast::ASE_DIRECTION_SRC
                      };
  std::vector<StreamType> start_streams;
  start_streams.push_back(type_1);
  start_streams.push_back(type_2);
  sUcastClientInterface->Start( bap_bd_addr, start_streams);
#endif
  StreamConnect conn_info;
  CodecQosConfig codec_qos_config;
  codec_qos_config.codec_config.codec_type = CodecIndex::CODEC_INDEX_SOURCE_LC3;
  codec_qos_config.codec_config.codec_priority =
                                  CodecPriority::CODEC_PRIORITY_DEFAULT;
  codec_qos_config.codec_config.sample_rate =
                                  CodecSampleRate::CODEC_SAMPLE_RATE_48000;
  codec_qos_config.codec_config.channel_mode =
                                  CodecChannelMode::CODEC_CHANNEL_MODE_MONO;
  //Frame_Duration
  UpdateFrameDuration(&codec_qos_config.codec_config,
                     static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_10));
  // LC3_Blocks_Per_SDU
  UpdateLc3BlocksPerSdu(&codec_qos_config.codec_config, 1);
  UpdateOctsPerFrame(&codec_qos_config.codec_config, 40);
  codec_qos_config.qos_config.cig_config = {
                                     .cig_id = 1,
                                     .cis_count = 2,
                                     .packing = 0x01, // interleaved
                                     .framing =  0x00, // unframed
                                     .max_tport_latency_m_to_s =  0x000a,
                                     .max_tport_latency_s_to_m = 0x000a,
                                     .sdu_interval_m_to_s = {0x10, 0x27, 0x00},
                                     .sdu_interval_s_to_m = {0x10, 0x27, 0x00}
                                    };
  CISConfig cis_config_1 = {
                                     .cis_id = 1,
                                     .max_sdu_m_to_s = 40,
                                     .max_sdu_s_to_m = 0,
                                     .phy_m_to_s = 0x02,
                                     .phy_s_to_m = 0x02,
                                     .rtn_m_to_s = 0x02,
                                     .rtn_s_to_m = 0x02
                           };
  CISConfig cis_config_2 = {
                                     .cis_id = 2,
                                     .max_sdu_m_to_s = 40,
                                     .max_sdu_s_to_m = 0,
                                     .phy_m_to_s = 0x02,
                                     .phy_s_to_m = 0x02,
                                     .rtn_m_to_s = 0x02,
                                     .rtn_s_to_m = 0x02
                           };
  codec_qos_config.qos_config.cis_configs.push_back(cis_config_1);
  codec_qos_config.qos_config.cis_configs.push_back(cis_config_2);
  codec_qos_config.qos_config.ascs_config =  {
                                     .cig_id = 1,
                                     .cis_id = 1,
                                     .bi_directional = false,
                                     .presentation_delay = {0x20, 0x4E, 0x00},
                                     .acquisition_delay = {0x00}
                                };
  conn_info.stream_type.type = 0x0004; // media
  conn_info.stream_type.direction = bluetooth::bap::ucast::ASE_DIRECTION_SINK;
  conn_info.codec_qos_config_pair.push_back(codec_qos_config);
  std::vector<StreamConnect> streams;
  streams.push_back(conn_info);

  codec_qos_config.qos_config.ascs_config.cis_id = 2;
  StreamConnect conn_info_2;
  conn_info_2.stream_type.type = 0x0004; // media
  conn_info_2.stream_type.direction = bluetooth::bap::ucast::ASE_DIRECTION_SINK;
  conn_info_2.codec_qos_config_pair.push_back(codec_qos_config);
  std::vector<StreamConnect> streams_2;
  streams_2.push_back(conn_info_2);

  // reconfig information
  std::vector<StreamReconfig> reconf_streams;
  codec_qos_config.qos_config.ascs_config.cis_id = 1;
  UpdateFrameDuration(&codec_qos_config.codec_config,
                    static_cast<uint8_t>(CodecFrameDuration::FRAME_DUR_7_5));

  codec_qos_config.qos_config.cig_config = {
                                     .cig_id = 1,
                                     .cis_count = 2,
                                     .packing = 0x01, // interleaved
                                     .framing =  0x00, // unframed
                                     .max_tport_latency_m_to_s =  0x000a,
                                     .max_tport_latency_s_to_m = 0x000a,
                                     .sdu_interval_m_to_s = {0x4C, 0x1D, 0x00},
                                     .sdu_interval_s_to_m = {0x4C, 0x1D, 0x00}
                                    };

  StreamReconfig reconf_info;
  reconf_info.stream_type.type = 0x0004; // media
  reconf_info.reconf_type = bluetooth::bap::ucast::StreamReconfigType::CODEC_CONFIG;
  reconf_info.stream_type.direction = bluetooth::bap::ucast::ASE_DIRECTION_SINK;
  reconf_info.codec_qos_config_pair.push_back(codec_qos_config);
  reconf_streams.push_back(reconf_info);

  std::vector<StreamReconfig> reconf_qos_streams;
  StreamReconfig reconf_qos_info;
  reconf_qos_info.stream_type.type = 0x0004; // media
  reconf_qos_info.reconf_type = bluetooth::bap::ucast::StreamReconfigType::QOS_CONFIG;
  reconf_qos_info.stream_type.direction = bluetooth::bap::ucast::ASE_DIRECTION_SINK;
  codec_qos_config.qos_config.cis_configs.clear();

  cis_config_1.rtn_m_to_s = 1;
  cis_config_1.rtn_s_to_m = 1;
  cis_config_2.rtn_m_to_s = 1;
  cis_config_2.rtn_s_to_m = 1;
  codec_qos_config.qos_config.cis_configs.push_back(cis_config_1);
  codec_qos_config.qos_config.cis_configs.push_back(cis_config_2);
  reconf_qos_info.codec_qos_config_pair.push_back(codec_qos_config);
  reconf_qos_streams.push_back(reconf_qos_info);

  StreamType type_1 = { .type = 0x0004,
                        .direction = bluetooth::bap::ucast::ASE_DIRECTION_SINK
                      };

  RawAddress bap_bd_addr_2;
  RawAddress::FromString("00:20:5B:00:FF:01", bap_bd_addr_2);

  std::vector<StreamType> start_streams;
  start_streams.push_back(type_1);

  char bap_test[150] = "generic";

  property_get("persist.vendor.service.bt.bap.test", bap_test, "generic");

      LOG(INFO) << __func__ << " property" << bap_test;

  if(!strcmp(bap_test, "generic")) {
    LOG(INFO) << __func__ << " going for generic test case";
    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(5);

    LOG(INFO) << __func__ << " going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);

    sleep(5);

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(5);

    LOG(INFO) << __func__ << " going for stream start";
    sUcastClientInterface->Start( bap_bd_addr, start_streams);

    sleep(5);

    LOG(INFO) << __func__ << " going for stream stop";
    sUcastClientInterface->Stop( bap_bd_addr, start_streams);

    sleep(5);

    LOG(INFO) << __func__ << "going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);

  } else if(!strcmp(bap_test, "connect")) {
    LOG(INFO) << __func__ << " going for connect test case";

    for ( uint8_t i = 0; i < 5; i++) {
      LOG(INFO) << __func__ << " iteration " << loghex(i);
      LOG(INFO) << __func__ << " going for connect";
      sUcastClientInterface->Connect( bap_bd_addr, true, streams);
      usleep( i* 1000 * 1000);
      LOG(INFO) << __func__ << " going for stream disconnect";
      sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);
    }
  } else if(!strcmp(bap_test, "release_in_streaming")) {
    LOG(INFO) << __func__ << " going for release_in_streaming test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(10);

    LOG(INFO) << __func__ << " going for stream start";
    sUcastClientInterface->Start( bap_bd_addr, start_streams);

    sleep(10);

    LOG(INFO) << __func__ << "going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);


  } else if(!strcmp(bap_test, "release_in_enabling")) {
    LOG(INFO) << __func__ << " going for release_in_enabling test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(10);

    LOG(INFO) << __func__ << " going for stream start";
    sUcastClientInterface->Start( bap_bd_addr, start_streams);

    usleep(150 *1000);

    LOG(INFO) << __func__ << "going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);


  } else if(!strcmp(bap_test, "release_in_disabling")) {
    LOG(INFO) << __func__ << " going for release_in_disabling test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(10);

    LOG(INFO) << __func__ << " going for stream start";
    sUcastClientInterface->Start( bap_bd_addr, start_streams);

    sleep(10);

    LOG(INFO) << __func__ << " going for stream stop";
    sUcastClientInterface->Stop( bap_bd_addr, start_streams);

    usleep(100 * 1000);
    LOG(INFO) << __func__ << "going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);

  } else if(!strcmp(bap_test, "disable_in_enabling")) {
    LOG(INFO) << __func__ << " going for disable_in_enabling test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(10);

    LOG(INFO) << __func__ << " going for stream start";
    sUcastClientInterface->Start( bap_bd_addr, start_streams);

    usleep(200 * 1000);
    LOG(INFO) << __func__ << "going for stream stop";
    sUcastClientInterface->Stop( bap_bd_addr, start_streams);

  } else if(!strcmp(bap_test, "disable_in_streaming")) {
    LOG(INFO) << __func__ << " going for disable_in_streaming test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(10);

    LOG(INFO) << __func__ << " going for stream start";
    sUcastClientInterface->Start( bap_bd_addr, start_streams);

    sleep(5);

    LOG(INFO) << __func__ << "going for stream stop";
    sUcastClientInterface->Stop( bap_bd_addr, start_streams);

  } else if(!strcmp(bap_test, "release_in_codec_configured")) {
    LOG(INFO) << __func__ << " going for release_in_codec_configured test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    usleep(2410 * 1000);
    LOG(INFO) << __func__ << "going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);

  } else if(!strcmp(bap_test, "release_in_qos_configured")) {
    LOG(INFO) << __func__ << " going for release_in_qos_configured test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(10);

    LOG(INFO) << __func__ << "going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);

  } else if(!strcmp(bap_test, "enable_in_qos_configured")) {
    LOG(INFO) << __func__ << " going for enable_in_qos_configured test case";

    LOG(INFO) << __func__ << " going for connect";
    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(10);

    LOG(INFO) << __func__ << "going for stream start";
    sUcastClientInterface->Start( bap_bd_addr, start_streams);

  } else if(!strcmp(bap_test, "start")) {
    LOG(INFO) << __func__ << " going for start test case";

    LOG(INFO) << __func__ << " going for stop while starting test case";


    for ( uint8_t i = 0; i < 5; i++) {
      LOG(INFO) << __func__ << " iteration " << loghex(i);
      LOG(INFO) << __func__ << " going for connect";
      sUcastClientInterface->Connect( bap_bd_addr, true, streams);

      sleep(5);
      LOG(INFO) << __func__ << " going for stream start";
      sUcastClientInterface->Start( bap_bd_addr, start_streams);
      usleep( i* 200 * 1000);
      LOG(INFO) << __func__ << " going for stream stop";
      sUcastClientInterface->Stop( bap_bd_addr, start_streams);
      sleep(5);

      LOG(INFO) << __func__ << " going for stream disconnect";
      sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);
    }

    LOG(INFO) << __func__ << " going for disconnect while starting test case";

    for ( uint8_t i = 0; i < 5; i++) {
      LOG(INFO) << __func__ << " iteration " << loghex(i);
      LOG(INFO) << __func__ << " going for connect";
      sUcastClientInterface->Connect( bap_bd_addr, true, streams);

      sleep(5);

      LOG(INFO) << __func__ << " going for stream start";
      sUcastClientInterface->Start( bap_bd_addr, start_streams);
      usleep( i* 200 * 1000);
      LOG(INFO) << __func__ << " going for stream disconnect";
      sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);
      sleep(5);
    }

  } else if(!strcmp(bap_test, "stop")) {
    LOG(INFO) << __func__ << " going for stop test case";
    LOG(INFO) << __func__ << " going for connect";

    for ( uint8_t i = 0; i < 5; i++) {
      LOG(INFO) << __func__ << " iteration " << loghex(i);
      LOG(INFO) << __func__ << " going for disconnect while stopping";
      sUcastClientInterface->Connect( bap_bd_addr, true, streams);

      sleep(5);

      LOG(INFO) << __func__ << " going for stream start";
      sUcastClientInterface->Start( bap_bd_addr, start_streams);

      sleep(5);

      LOG(INFO) << __func__ << " going for stream stop";
      sUcastClientInterface->Stop( bap_bd_addr, start_streams);
      usleep( i* 200 * 1000);

      LOG(INFO) << __func__ << " going for stream disconnect";
      sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);
    }

  } else if(!strcmp(bap_test, "stop")) {
    LOG(INFO) << __func__ << " going for stop test case";
    LOG(INFO) << __func__ << " going for connect";

    for ( uint8_t i = 0; i < 5; i++) {
      LOG(INFO) << __func__ << " iteration " << loghex(i);
      LOG(INFO) << __func__ << " going for disconnect while stopping";
      sUcastClientInterface->Connect( bap_bd_addr, true, streams);

      sleep(5);

      LOG(INFO) << __func__ << " going for stream start";
      sUcastClientInterface->Start( bap_bd_addr, start_streams);

      sleep(5);

      LOG(INFO) << __func__ << " going for stream stop";
      sUcastClientInterface->Stop( bap_bd_addr, start_streams);
      usleep( i* 200 * 1000);

      LOG(INFO) << __func__ << " going for stream disconnect";
      sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);
    }
  } else if(!strcmp(bap_test, "reconfigure")) {
    LOG(INFO) << __func__ << " going for reconfigure test case";
    LOG(INFO) << __func__ << " going for connect";

    sUcastClientInterface->Connect( bap_bd_addr, true, streams);

    sleep(5);

    LOG(INFO) << __func__ << " going for stream codec reconfig";
    sUcastClientInterface->Reconfigure( bap_bd_addr, reconf_streams);

    sleep(5);

    LOG(INFO) << __func__ << " going for stream qos reconfig";
    sUcastClientInterface->Reconfigure( bap_bd_addr, reconf_qos_streams);

    sleep(5);

    LOG(INFO) << __func__ << " going for stream disconnect";
    sUcastClientInterface->Disconnect( bap_bd_addr, start_streams);

  }

  LOG(INFO) << __func__ << " Test completed";
#if 0
  sleep(2);
  LOG(INFO) << __func__ << "going for connect";
  sUcastClientInterface->Connect( bap_bd_addr);
  sleep(7);
  LOG(INFO) << __func__ << "going for discovery";
  sUcastClientInterface->StartDiscovery( bap_bd_addr);
  sleep(2);
  LOG(INFO) << __func__ << "going for getAudiocontexts";
  sUcastClientInterface->GetAvailableAudioContexts( bap_bd_addr);
  sleep(2);
  LOG(INFO) << __func__ << "going for disconnect";
  sUcastClientInterface->Disconnect( bap_bd_addr);
  sleep(1);
  sUcastClientInterface->Cleanup();
  sleep(1);
  sUcastClientInterface->Init(&sUcastClientCallbacks);
  sleep(1);
  LOG(INFO) << __func__ << "going for connect 2 ";
  sUcastClientInterface->Connect( bap_bd_addr);
  sleep(7);
  LOG(INFO) << __func__ << "going for discovery 2";
  sUcastClientInterface->StartDiscovery( bap_bd_addr);
  sleep(2);
  LOG(INFO) << __func__ << "going for getAudiocontexts 2";
  sUcastClientInterface->GetAvailableAudioContexts( bap_bd_addr);
  sleep(2);
    LOG(INFO) << __func__ << "going for disconnect 2";
  sUcastClientInterface->Disconnect( bap_bd_addr);
  sleep(1);
  sUcastClientInterface->Cleanup();
#endif
}

bool test_bap_uclient (RawAddress& bd_addr) {
  test_thread = thread_new("test_bap_uclient");
  LOG(INFO) << __func__ << "going for test setup";
  bap_bd_addr = bd_addr;
  thread_post(test_thread, event_test_bap_uclient, NULL);
  return true;
}

// PACS related test code
using bluetooth::bap::pacs::PacsClientInterface;
using bluetooth::bap::pacs::PacsClientCallbacks;

static PacsClientInterface* sPacsClientInterface = nullptr;
static uint16_t pacs_client_id = 0;
static RawAddress pac_bd_addr;

class PacsClientCallbacksImpl : public PacsClientCallbacks {
 public:
  ~PacsClientCallbacksImpl() = default;
  void OnInitialized(int status,
                     int client_id) override {
    LOG(WARNING) << __func__ << client_id;
    pacs_client_id = client_id;
  }
  void OnConnectionState(const RawAddress& bd_addr,
                         ConnectionState state) override {
    LOG(WARNING) << __func__;
    if(state == ConnectionState::CONNECTED)  {
      LOG(WARNING) << __func__ << "connected";
    } else if(state == ConnectionState::DISCONNECTED)  {
      LOG(WARNING) << __func__ << "Disconnected";
    }

  }
  void OnAudioContextAvailable(const RawAddress& bd_addr,
                        uint32_t available_contexts) override {
    LOG(INFO) << __func__;
  }
   void OnSearchComplete(int status, const RawAddress& address,
                         std::vector<bluetooth::bap::pacs::CodecConfig> sink_pac_records,
                         std::vector<bluetooth::bap::pacs::CodecConfig> src_pac_records,
                         uint32_t sink_locations,
                         uint32_t src_locations,
                         uint32_t available_contexts,
                         uint32_t supported_contexts) override {
    LOG(WARNING) << __func__;
  }
};

static PacsClientCallbacksImpl sPacsClientCallbacks;

static void event_test_pacs(UNUSED_ATTR void* context) {
  sPacsClientInterface = btif_pacs_client_get_interface();
  sPacsClientInterface->Init(&sPacsClientCallbacks);
  sleep(1);
  LOG(INFO) << __func__ << "going for connect";
  sPacsClientInterface->Connect(pacs_client_id, pac_bd_addr);
  sleep(7);
  LOG(INFO) << __func__ << "going for discovery";
  sPacsClientInterface->StartDiscovery(pacs_client_id, pac_bd_addr);
  sleep(2);
  LOG(INFO) << __func__ << "going for getAudiocontexts";
  sPacsClientInterface->GetAvailableAudioContexts(pacs_client_id, pac_bd_addr);
  sleep(2);
    LOG(INFO) << __func__ << "going for disconnect";
  sPacsClientInterface->Disconnect(pacs_client_id, pac_bd_addr);

  sleep(2);
  LOG(INFO) << __func__ << "going for connect";
  sPacsClientInterface->Connect(pacs_client_id, pac_bd_addr);
  sleep(7);
  LOG(INFO) << __func__ << "going for discovery";
  sPacsClientInterface->StartDiscovery(pacs_client_id, pac_bd_addr);
  sleep(2);
  LOG(INFO) << __func__ << "going for getAudiocontexts";
  sPacsClientInterface->GetAvailableAudioContexts(pacs_client_id, pac_bd_addr);
  sleep(2);
  LOG(INFO) << __func__ << "going for disconnect";
  sPacsClientInterface->Disconnect(pacs_client_id, pac_bd_addr);

  sleep(1);
  sPacsClientInterface->Cleanup(pacs_client_id);

  sleep(1);

  sPacsClientInterface->Init(&sPacsClientCallbacks);
  sleep(1);
  LOG(INFO) << __func__ << "going for connect 2 ";
  sPacsClientInterface->Connect(pacs_client_id, pac_bd_addr);
  sleep(7);
  LOG(INFO) << __func__ << "going for discovery 2";
  sPacsClientInterface->StartDiscovery(pacs_client_id, pac_bd_addr);
  sleep(2);
  LOG(INFO) << __func__ << "going for getAudiocontexts 2";
  sPacsClientInterface->GetAvailableAudioContexts(pacs_client_id, pac_bd_addr);
  sleep(2);
    LOG(INFO) << __func__ << "going for disconnect 2";
  sPacsClientInterface->Disconnect(pacs_client_id, pac_bd_addr);

  sleep(1);
  sPacsClientInterface->Cleanup(pacs_client_id);

}

bool test_pacs (RawAddress& bd_addr) {

  test_thread = thread_new("test_pacs");
  pac_bd_addr = bd_addr;
  thread_post(test_thread, event_test_pacs, NULL);
  return true;
}