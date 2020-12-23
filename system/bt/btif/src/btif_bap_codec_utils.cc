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

// Capabilities to be stored on CodecConfig structure :
// Supported_Sampling_Frequencies  ( codec config sampling rate )
// Audio_Channel_Counts ( codec config channel mode )
// Supported_Frame_Durations ( 1st byte of codec specific 1 ) 
// Max_Supported_LC3_Frames_Per_SDU  ( 2nd byte of codec specific 1)
// Preferred_Audio_Contexts ( 3&4 bytes of codec specific 1 )
// Supported_Octets_Per_Codec_Frame ( first 4 bytes codec specific 2 )
// Vendor_Specific Metadata ( first 4 bytes of codec specific 3)
// ( LC3Q version of 4 bytes )

// Configurations to be stored in CodecConfig structure :
// Sampling_Frequency  ( codec config sampling rate )
// Audio_Channel_Allocation ( codec config channel mode )
// Frame_Duration  ( 5th bye of codec specific 1 ) 
// LC3_Blocks_Per_SDU ( 6th byte of codec specific 1 )
// Octets_Per_Codec_Frame ( 2 bytes  )  ( 5&6th bytes of codec specific 2 )
// Vendor_Specific Metadata ( first 4 bytes of codec specific 3)  
// ( LC3Q version of 4 bytes)

#include <base/logging.h>
#include <hardware/bluetooth.h>
#include <hardware/bt_pacs_client.h>


using bluetooth::bap::pacs::CodecConfig;

constexpr uint8_t  CAP_SUP_FRAME_DUR_INDEX           = 0x00; // CS1
constexpr uint8_t  CAP_MAX_SUP_LC3_FRAMES_INDEX      = 0x01; // CS1
constexpr uint8_t  CAP_PREF_AUDIO_CONT_INDEX         = 0x02; // CS1
constexpr uint8_t  CAP_SUP_OCTS_PER_FRAME_INDEX      = 0x00; // CS2
constexpr uint8_t  CAP_VENDOR_METADATA_INDEX         = 0x00; // CS3

constexpr uint8_t  CONFIG_FRAME_DUR_INDEX           = 0x04; // CS1
constexpr uint8_t  CONFIG_LC3_BLOCKS_INDEX          = 0x05; // CS1
constexpr uint8_t  CONFIG_OCTS_PER_FRAME_INDEX      = 0x04; // CS2


// capabilities
bool UpdateCapSupFrameDurations(CodecConfig *config , uint8_t sup_frame) {
  config->codec_specific_1 &= ~(0xFF << (CAP_SUP_FRAME_DUR_INDEX * 8));
  config->codec_specific_1 |= sup_frame << (CAP_SUP_FRAME_DUR_INDEX * 8);
  return true;
}

bool UpdateCapMaxSupLc3Frames(CodecConfig *config,
                                uint8_t max_sup_lc3_frames) {
  config->codec_specific_1 &= ~(0xFF << (CAP_MAX_SUP_LC3_FRAMES_INDEX * 8));
  config->codec_specific_1 |= max_sup_lc3_frames <<
                               (CAP_MAX_SUP_LC3_FRAMES_INDEX * 8);
  return true;
}


bool UpdateCapPreferredContexts(CodecConfig *config, uint16_t contexts) {
  config->codec_specific_1 &= ~(0xFFFF << (CAP_PREF_AUDIO_CONT_INDEX * 8));
  config->codec_specific_1 |= contexts << (CAP_PREF_AUDIO_CONT_INDEX * 8);
  return true;
}


bool UpdateCapSupOctsPerFrame(CodecConfig *config,
                              uint32_t octs_per_frame) {
  config->codec_specific_2 &= ~(0xFFFFFFFF <<
                          (CAP_SUP_OCTS_PER_FRAME_INDEX * 8));
  config->codec_specific_2 |= octs_per_frame <<
                              (CAP_SUP_OCTS_PER_FRAME_INDEX * 8);
  return true;
}

bool UpdateCapVendorMetaData(CodecConfig *config, uint32_t meta_data) {

  config->codec_specific_3 &= ~(0xFFFFFFFF << (CAP_VENDOR_METADATA_INDEX * 8));
  config->codec_specific_3 |= meta_data << (CAP_VENDOR_METADATA_INDEX * 8);
  return true;
}

uint8_t GetCapSupFrameDurations(CodecConfig *config) {
  return (config->codec_specific_1 >> (8*CAP_SUP_FRAME_DUR_INDEX))
                            & 0xff;
}

uint8_t GetCapMaxSupLc3Frames(CodecConfig *config) {
  if (((config->codec_specific_1 >>
                (8*CAP_MAX_SUP_LC3_FRAMES_INDEX)) & 0xff) == 0x0) {
    LOG(WARNING) << __func__ << "max supported LC3 frames is null";
    return 0x01;
  } else
    return (config->codec_specific_1 >>
               (8*CAP_MAX_SUP_LC3_FRAMES_INDEX)) & 0xff;
}

uint16_t GetCapPreferredContexts(CodecConfig *config) {
  return (config->codec_specific_1 >>
                (8*CAP_PREF_AUDIO_CONT_INDEX)) & 0xffff;
}

uint32_t GetCapSupOctsPerFrame(CodecConfig *config) {
  return (config->codec_specific_2 >>
                (8*CAP_SUP_OCTS_PER_FRAME_INDEX)) & 0xffffffff;
}

uint32_t GetCapVendorMetaData(CodecConfig *config) {
  return (config->codec_specific_3 >>
                (8*CAP_VENDOR_METADATA_INDEX)) & 0xffffffff;
}

// configurations
bool UpdateFrameDuration(CodecConfig *config , uint8_t frame_dur) {
  uint64_t value = 0xFF;
  config->codec_specific_1 &= ~(value << (CONFIG_FRAME_DUR_INDEX*8));
  config->codec_specific_1 |=  static_cast<uint64_t>(frame_dur)  <<
                               (CONFIG_FRAME_DUR_INDEX * 8);
  return true;
}

bool UpdateLc3BlocksPerSdu(CodecConfig *config,
                                uint8_t lc3_blocks_per_sdu) {
  uint64_t value = 0xFF;
  config->codec_specific_1 &= ~(value << (CONFIG_LC3_BLOCKS_INDEX * 8));
  config->codec_specific_1 |=  static_cast<uint64_t>(lc3_blocks_per_sdu) <<
                               (CONFIG_LC3_BLOCKS_INDEX * 8);
  return true;
}

bool UpdateOctsPerFrame(CodecConfig *config , uint16_t octs_per_frame) {
  uint64_t value = 0xFFFF;
  config->codec_specific_2 &= ~(value << (CONFIG_OCTS_PER_FRAME_INDEX * 8));
  config->codec_specific_2 |=
                    static_cast<uint64_t>(octs_per_frame) <<
                    (CONFIG_OCTS_PER_FRAME_INDEX * 8);
  return true;
}

uint8_t GetFrameDuration(CodecConfig *config) {
  return (config->codec_specific_1 >>
                (8*CONFIG_FRAME_DUR_INDEX)) & 0xff;
}

uint8_t GetLc3BlocksPerSdu(CodecConfig *config) {
  return (config->codec_specific_1 >>
                (8*CONFIG_LC3_BLOCKS_INDEX)) & 0xff;
}

uint16_t GetOctsPerFrame(CodecConfig *config) {
  return (config->codec_specific_2 >>
                (8*CONFIG_OCTS_PER_FRAME_INDEX)) & 0xffff;
}


bool IsCodecConfigEqual(CodecConfig *src_config, CodecConfig *dst_config) {
  // first check if passed codec configs are configurations or
  // capabilities using first byte of codec specific 1
  if(src_config == nullptr || dst_config == nullptr) {
    return false;
  }

  bool is_src_capability = src_config->codec_specific_1 & 0XFF;
  bool is_dst_capability = dst_config->codec_specific_1 & 0XFF;

  // check the codec type
  if(src_config->codec_type != dst_config->codec_type) {
    LOG(WARNING) << __func__ << " No match for codec type ";
    return false;
  }

  // check sample rate
  if(src_config->sample_rate != dst_config->sample_rate) {
    LOG(WARNING) << __func__ << "No match for sample rate";
    return false;
  }

  // check channel mode
  if(!(static_cast<int>(src_config->channel_mode) &
       static_cast<int>(dst_config->channel_mode))) {
    LOG(WARNING) << __func__ << " No match for channel mode ";
    return false;
  }

  if((is_src_capability && is_dst_capability) ||
     (!is_src_capability && !is_dst_capability)) {
    if(src_config->codec_specific_1 != dst_config->codec_specific_1 ||
       src_config->codec_specific_2 != dst_config->codec_specific_2 ||
       src_config->codec_specific_3 != dst_config->codec_specific_3) {
      return false;
    }
  } else if(is_src_capability || is_dst_capability) {
    CodecConfig *cap_config = is_src_capability ? src_config:dst_config;
    CodecConfig *oth_config = is_src_capability ? dst_config:src_config;

    uint8_t cap_sup_frames = GetCapSupFrameDurations(cap_config);
    uint8_t cap_max_sup_lc3_frames = GetCapMaxSupLc3Frames(cap_config);
    uint16_t cap_min_sup_octs = GetCapSupOctsPerFrame(cap_config) & 0xFFFF;
    uint16_t cap_max_sup_octs = (GetCapSupOctsPerFrame(cap_config)
                             & 0xFFFF0000) >> 16;
    uint8_t frame_dur = GetFrameDuration(oth_config);
    uint8_t lc3_blocks_per_sdu = GetLc3BlocksPerSdu(oth_config);
    uint16_t octs_per_frame = GetOctsPerFrame(oth_config);

    if(!(cap_sup_frames & (0x01 << frame_dur))) {
      LOG(WARNING) << __func__ << " No match for frame duration ";
      return false;
    }

    if(cap_max_sup_lc3_frames && lc3_blocks_per_sdu) {
      if(cap_max_sup_lc3_frames < lc3_blocks_per_sdu *
                      static_cast<uint8_t> (oth_config->channel_mode)) {
        LOG(WARNING) << __func__ << " No match for frame duration ";
        return false;
      }
    }
    if( octs_per_frame < cap_min_sup_octs ||
        octs_per_frame > cap_max_sup_octs) {
      LOG(WARNING) << __func__ << " octs per frame not in limits ";
      return true;
    }
  }
  return true;
}








