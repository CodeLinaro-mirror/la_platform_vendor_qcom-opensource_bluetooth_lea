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
#include <stdint.h>
#include "osi/include/alarm.h"
#include <raw_address.h>

namespace bluetooth {
namespace bap {
namespace alarm {

class BapAlarmCallbacks {
  public:
    virtual ~BapAlarmCallbacks() = default;

    /** Callback for timer timeout */
    virtual void OnTimeout(void* data) = 0;
};

class BapAlarm {
  public:
    virtual ~BapAlarm() = default;

    static void Initialize(BapAlarmCallbacks* callbacks);
    static void CleanUp();
    static BapAlarm* Get();

    virtual alarm_t* Create(const char* name) = 0;

    virtual void Delete(alarm_t* alarm) = 0;

    virtual void Start(alarm_t* alarm, period_ms_t interval_ms,
                              void* data) = 0;

    virtual void Stop(alarm_t* alarm) = 0;

    virtual bool IsScheduled(const alarm_t* alarm) = 0;

    virtual void Timeout(void* data) = 0;
};

} //alarm
} //bap
} //bluetooth