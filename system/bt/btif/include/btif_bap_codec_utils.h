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

#include <stdbool.h>
#include <stddef.h>

#include <hardware/bt_pacs_client.h>
#include "bt_types.h"

using bluetooth::bap::pacs::CodecConfig;

bool UpdateCapSupFrameDurations(CodecConfig *config , uint8_t sup_frame);

bool UpdateCapMaxSupLc3Frames(CodecConfig *config,
                                uint8_t max_sup_lc3_frames);


bool UpdateCapPreferredContexts(CodecConfig *config, uint16_t contexts);


bool UpdateCapSupOctsPerFrame(CodecConfig *config,
                                          uint32_t octs_per_frame);


bool UpdateCapVendorMetaData(CodecConfig *config, uint32_t meta_data);

uint8_t GetCapSupFrameDurations(CodecConfig *config);

uint8_t GetCapMaxSupLc3Frames(CodecConfig *config);

uint16_t GetCapPreferredContexts(CodecConfig *config);

uint32_t GetCapSupOctsPerFrame(CodecConfig *config);

uint32_t GetCapVendorMetaData(CodecConfig *config);

// configurations
bool UpdateFrameDuration(CodecConfig *config , uint8_t frame_dur);

bool UpdateLc3BlocksPerSdu(CodecConfig *config,
                                uint8_t lc3_blocks_per_sdu) ;

bool UpdateOctsPerFrame(CodecConfig *config , uint16_t octs_per_frame);

uint8_t GetFrameDuration(CodecConfig *config);

uint8_t GetLc3BlocksPerSdu(CodecConfig *config);

uint16_t GetOctsPerFrame(CodecConfig *config);


bool IsCodecConfigEqual(CodecConfig *src_config, CodecConfig *dst_config);


