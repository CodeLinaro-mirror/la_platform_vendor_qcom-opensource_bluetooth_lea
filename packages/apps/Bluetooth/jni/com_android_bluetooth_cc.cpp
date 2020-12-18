/*
 *Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 *Not a contribution
 */
/*
 * Copyright 2012 The Android Open Source Project
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *      http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#define LOG_TAG "BluetoothCCServiceJni"

#define LOG_NDEBUG 0

#include <base/bind.h>
#include <base/callback.h>
#include <map>
#include <mutex>
#include <shared_mutex>
#include <vector>

#include "android_runtime/AndroidRuntime.h"
#include "base/logging.h"
#include "com_android_bluetooth.h"
#include "hardware/bluetooth.h"
#include "hardware/bluetooth_callcontrol_callbacks.h"
#include "hardware/bluetooth_callcontrol_interface.h"

using bluetooth::call_control::CallControllerCallbacks;
using bluetooth::call_control::CallControllerInterface;
using bluetooth::Uuid;
static CallControllerInterface* sCallControllerInterface = nullptr;

namespace android {
static jmethodID method_OnConnectionStateChanged;
static jmethodID method_CallControlPointChangedRequest;
static std::shared_timed_mutex interface_mutex;
static jobject mCallbacksObj = nullptr;
static std::shared_timed_mutex callbacks_mutex;

class CallControllerCallbacksImpl : public CallControllerCallbacks {
   public:
  ~CallControllerCallbacksImpl() = default;
  void ConnectionStateCallback(uint8_t state, const RawAddress& bd_addr) override {
    LOG(INFO) << __func__;
    std::shared_lock<std::shared_timed_mutex> lock(callbacks_mutex);
    CallbackEnv sCallbackEnv(__func__);
    if (!sCallbackEnv.valid() || mCallbacksObj == nullptr) return;
    ScopedLocalRef<jbyteArray> addr(
        sCallbackEnv.get(), sCallbackEnv->NewByteArray(sizeof(RawAddress)));
    if (!addr.get()) {
      LOG(ERROR) << "Failed to new jbyteArray bd addr for connection state";
      return;
    }
    sCallbackEnv->SetByteArrayRegion(addr.get(), 0, sizeof(RawAddress),
                                     (jbyte*)&bd_addr);
    sCallbackEnv->CallVoidMethod(mCallbacksObj, method_OnConnectionStateChanged,
                                 (jint)state, addr.get());
  }

  void CallControlCallback(uint8_t op,uint8_t index, char* uri, const RawAddress& bd_addr) override {
    LOG(INFO) << __func__;
    std::shared_lock<std::shared_timed_mutex> lock(callbacks_mutex);
    CallbackEnv sCallbackEnv(__func__);
    if (!sCallbackEnv.valid() || mCallbacksObj == nullptr) return;

    ScopedLocalRef<jbyteArray> addr(
        sCallbackEnv.get(), sCallbackEnv->NewByteArray(sizeof(RawAddress)));
    if (!addr.get()) {
      LOG(ERROR) << "Failed to new jbyteArray bd addr for connection state";
      return;
    }
     char null_str[] = "";
    if (uri != nullptr && !sCallbackEnv.isValidUtf(uri)) {
      android_errorWriteLog(0x534e4554, "109838537");
      ALOGE("%s: number is not a valid URI string.", __func__);
      uri = null_str;
    }

    ScopedLocalRef<jstring> originate_uri(sCallbackEnv.get(),
                                      sCallbackEnv->NewStringUTF(uri));
    sCallbackEnv->SetByteArrayRegion(addr.get(), 0, sizeof(RawAddress),
                                     (jbyte*)&bd_addr);
    sCallbackEnv->CallVoidMethod(mCallbacksObj, method_CallControlPointChangedRequest,
                                  (jint)op, (jint)index, originate_uri.get(), addr.get());
  }
};

static CallControllerCallbacksImpl sCallControllerCallbacks;

static void classInitNative(JNIEnv* env, jclass clazz) {
  LOG(INFO) << __func__ << ": class init native";
  method_OnConnectionStateChanged =
      env->GetMethodID(clazz, "OnConnectionStateChanged", "(I[B)V");
  LOG(INFO) << __func__ << ": class init native 1";
  method_CallControlPointChangedRequest =
      env->GetMethodID(clazz, "CallControlPointChangedRequest", "(IILjava/lang/String;[B)V");
  LOG(INFO) << __func__ << ": class init native 2";

  LOG(INFO) << __func__ << ": succeeds";
}

static void initializeNative(JNIEnv* env, jobject object, jstring uuid,
                      jint max_ccs_clients, jboolean inband_ringing_enabled) {
  std::unique_lock<std::shared_timed_mutex> interface_lock(interface_mutex);
  std::unique_lock<std::shared_timed_mutex> callbacks_lock(callbacks_mutex);

  const bt_interface_t* btInf = getBluetoothInterface();
  if (!btInf) {
    ALOGE("%s: Bluetooth module is not loaded", __func__);
    jniThrowIOException(env, EINVAL);
    return;
  }

  if (sCallControllerInterface) {
    ALOGI("%s: Cleaning up Bluetooth CallControl Interface before initializing",
          __func__);
    sCallControllerInterface->Cleanup();
    sCallControllerInterface = nullptr;
  }

  if (mCallbacksObj) {
    ALOGI("%s: Cleaning up Bluetooth CallControl callback object", __func__);
    env->DeleteGlobalRef(mCallbacksObj);
    mCallbacksObj = nullptr;
  }

  const char* _uuid = env->GetStringUTFChars(uuid, nullptr);

  sCallControllerInterface =
      (CallControllerInterface*)btInf->get_profile_interface(
          BT_PROFILE_CC_ID);
  if (!sCallControllerInterface) {
    ALOGW("%s: Failed to get Bluetooth CallControl Interface", __func__);
    jniThrowIOException(env, EINVAL);
    return;
  }
  bt_status_t status =
      sCallControllerInterface->Init(&sCallControllerCallbacks,
                                   bluetooth::Uuid::FromString(_uuid), max_ccs_clients, inband_ringing_enabled);
  if (status != BT_STATUS_SUCCESS) {
    ALOGE("%s: Failed to initialize LE audio Call control Interface, status: %d",
          __func__, status);
    sCallControllerInterface = nullptr;
    return;
  }

  env->ReleaseStringUTFChars(uuid, _uuid);
  mCallbacksObj = env->NewGlobalRef(object);
}

static void cleanupNative(JNIEnv* env, jobject object) {
  std::unique_lock<std::shared_timed_mutex> interface_lock(interface_mutex);
  std::unique_lock<std::shared_timed_mutex> callbacks_lock(callbacks_mutex);

  const bt_interface_t* btInf = getBluetoothInterface();
  if (btInf == nullptr) {
    LOG(ERROR) << "Bluetooth module is not loaded";
    return;
  }

  if (sCallControllerInterface != nullptr) {
    sCallControllerInterface->Cleanup();
    sCallControllerInterface = nullptr;
  }

  if (mCallbacksObj != nullptr) {
    env->DeleteGlobalRef(mCallbacksObj);
    mCallbacksObj = nullptr;
  }
}

static jboolean updateBearerNameNative(JNIEnv* env, jobject object,
                                   jstring operator_str) {
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) {
    ALOGW("%s: sCallControllerInterface is null", __func__);
    return JNI_FALSE;
  }
  const char* operator_name = env->GetStringUTFChars(operator_str, nullptr);
  bt_status_t status =
      sCallControllerInterface->updateBearerName((uint8_t*)operator_name);
  if (status != BT_STATUS_SUCCESS) {
    ALOGE("Failed sending cops response, status: %d", status);
  }
  env->ReleaseStringUTFChars(operator_str, operator_name);
  return (status == BT_STATUS_SUCCESS) ? JNI_TRUE : JNI_FALSE;
}

static jboolean updateBearerTechnologyNative(JNIEnv* env, jobject object,
                                 jint bearer_tech) {
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) {
    ALOGW("%s: sCallControllerInterface is null", __func__);
    return JNI_FALSE;
  }
  bt_status_t status = sCallControllerInterface->updateBearerTechnology(bearer_tech);
  if (status != BT_STATUS_SUCCESS) {
    ALOGE("Failed HF connection, status: %d", status);
  }
  return (status == BT_STATUS_SUCCESS) ? JNI_TRUE : JNI_FALSE;
}

static jboolean updateSupportedBearerListNative(JNIEnv* env, jobject object,
                                 jstring bearer_list) {
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) {
    ALOGW("%s: sCallControllerInterface is null", __func__);
    return JNI_FALSE;
  }
  const char* list_bearer_string = env->GetStringUTFChars(bearer_list, nullptr);
  bt_status_t status = sCallControllerInterface->updateSupportedBearerList((uint8_t*)list_bearer_string);
  if (status != BT_STATUS_SUCCESS) {
    ALOGE("Failed HF connection, status: %d", status);
  }
  env->ReleaseStringUTFChars(bearer_list, list_bearer_string);
  return (status == BT_STATUS_SUCCESS) ? JNI_TRUE : JNI_FALSE;
}


static jboolean callControlPointOpcodeSupportedNative(JNIEnv* env, jobject object,
                                                 jint feature) {
   std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
   if (!sCallControllerInterface) {
     ALOGW("%s: sCallControllerInterface is null", __func__);
     return JNI_FALSE;
   }
   bt_status_t status = sCallControllerInterface->CallControlOptionalOpSUpported(feature);
   return (status == BT_STATUS_SUCCESS) ? JNI_TRUE : JNI_FALSE;
}

static jboolean UpdateStatusFlagsNative(JNIEnv* env, jobject object,
                                         jint flags) {
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) {
    ALOGW("%s: sCallControllerInterface is null", __func__);
    return JNI_FALSE;
  }
  bt_status_t status = sCallControllerInterface->updateStatusFlags(flags);

  return (status == BT_STATUS_SUCCESS) ? JNI_TRUE : JNI_FALSE;
}

static jboolean updateSignalStatusNative(JNIEnv* env, jobject object,
                                          jint signal) {
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) {
    ALOGW("%s: sCallControllerInterface is null", __func__);
    return JNI_FALSE;
  }
  bt_status_t status = sCallControllerInterface->updateSignalStatus(signal);
  if (status != BT_STATUS_SUCCESS) {
    ALOGE("FAILED to notify device status, status: %d", status);
  }
  return (status == BT_STATUS_SUCCESS) ? JNI_TRUE : JNI_FALSE;
}

static jboolean callControlResponseNative(JNIEnv* env, jobject object,
                          jint op, jint index, jint status) {
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) {
    ALOGW("%s: sCallControllerInterface is null", __func__);
    return JNI_FALSE;
  }
  bt_status_t ret_status =
      sCallControllerInterface->callControlResponse(op, index, status);
  if (ret_status != BT_STATUS_SUCCESS) {
    ALOGE("Failed to send callControlResponseNative, status: %d", ret_status);
  }
  return (ret_status == BT_STATUS_SUCCESS) ? JNI_TRUE : JNI_FALSE;
}

static jboolean setActiveDeviceNative(JNIEnv* env, jobject object,
                                          jint set_id, jbyteArray address) {
  LOG(INFO) << __func__;
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) return JNI_FALSE;
  jbyte* addr = env->GetByteArrayElements(address, nullptr);
  if (!addr) {
   jniThrowIOException(env, EINVAL);
   return JNI_FALSE;
  }
  RawAddress* tmpraw = (RawAddress*)addr;
  sCallControllerInterface->SetActiveDevice(*tmpraw, set_id);
  env->ReleaseByteArrayElements(address, addr, 0);

  return JNI_TRUE;
}

static jboolean callStateNative(JNIEnv* env, jobject object, jint index,
                   jint state, jint flags) {
  LOG(INFO) << __func__;
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) {
    ALOGW("%s: sCallControllerInterface is null", __func__);
    return JNI_FALSE;
  }
  sCallControllerInterface->CallState(index, state, flags);
  return JNI_TRUE;
}

static jboolean contentControlIdNative(JNIEnv* env, jobject object,
                                           jint ccid) {

  LOG(INFO) << __func__;
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) return JNI_FALSE;

  sCallControllerInterface->ContentControlId(ccid);
  return JNI_TRUE;
}

static jboolean disconnectNative(JNIEnv* env, jobject object,
                                           jbyteArray address) {

  LOG(INFO) << __func__;
  std::shared_lock<std::shared_timed_mutex> lock(interface_mutex);
  if (!sCallControllerInterface) return JNI_FALSE;

  jbyte* addr = env->GetByteArrayElements(address, nullptr);
  if (!addr) {
   jniThrowIOException(env, EINVAL);
   return JNI_FALSE;
  }
  RawAddress* tmpraw = (RawAddress*)addr;

  sCallControllerInterface->Disconnect(*tmpraw);
  env->ReleaseByteArrayElements(address, addr, 0);
  return JNI_TRUE;
}

static JNINativeMethod sMethods[] = {
    {"classInitNative", "()V", (void*)classInitNative},
    {"initializeNative", "(Ljava/lang/String;IZ)V", (void*)initializeNative},
    {"cleanupNative", "()V", (void*)cleanupNative},
    {"updateBearerNameNative", "(Ljava/lang/String;)Z", (void*)updateBearerNameNative},
    {"updateBearerTechnologyNative", "(I)Z", (void*)updateBearerTechnologyNative},
    {"updateSupportedBearerListNative", "(Ljava/lang/String;)Z", (void*)updateSupportedBearerListNative},
    {"updateSignalStatusNative", "(I)Z", (void*)updateSignalStatusNative},
    {"UpdateStatusFlagsNative", "(I)Z", (void*)UpdateStatusFlagsNative},
    {"callControlResponseNative", "(III)Z", (void*)callControlResponseNative},
    {"callStateNative", "(III)Z", (void*)callStateNative},
    {"callControlPointOpcodeSupportedNative", "(I)Z", (void*)callControlPointOpcodeSupportedNative},
    {"setActiveDeviceNative", "(I[B)Z", (void*)setActiveDeviceNative},
    {"contentControlIdNative", "(I)Z", (void*)contentControlIdNative},
    {"disconnectNative", "([B)Z", (void*)disconnectNative},
};

int register_com_android_bluetooth_call_controller(JNIEnv* env) {
  return jniRegisterNativeMethods(
      env, "com/android/bluetooth/cc/CCNativeInterface",
      sMethods, NELEM(sMethods));
}
}  // namespace android
