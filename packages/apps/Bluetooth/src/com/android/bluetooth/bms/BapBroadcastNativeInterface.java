/*
 * Copyright (c) 2020, The Linux Foundation. All rights reserved.

 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *     * Redistributions of source code must retain the above copyright
 *       notice, this list of conditions and the following disclaimer.
 *     * Redistributions in binary form must reproduce the above
 *       copyright notice, this list of conditions and the following
 *       disclaimer in the documentation and/or other materials provided
 *       with the distribution.
 *     * Neither the name of The Linux Foundation nor the names of its
 *       contributors may be used to endorse or promote products derived
 *       from this software without specific prior written permission.

 * THIS SOFTWARE IS PROVIDED "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NON-INFRINGEMENT
 * ARE DISCLAIMED.  IN NO EVENT SHALL THE COPYRIGHT OWNER OR CONTRIBUTORS
 * BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR
 * CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF
 * SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR
 * BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY,
 * WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE
 * OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN
 * IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

package com.android.bluetooth.bms;

import android.bluetooth.BluetoothBapBroadcast;
import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothCodecConfig;
import android.bluetooth.BluetoothCodecStatus;
import android.util.Log;
import java.util.List;

import com.android.bluetooth.Utils;
import com.android.internal.annotations.GuardedBy;
import com.android.internal.annotations.VisibleForTesting;
import java.util.Arrays;

/**
 * BAP Broadcast Native Interface to/from JNI.
 */

public class BapBroadcastNativeInterface {
    private static final String TAG = "BapBroadcastNativeInterface";
    private static final boolean DBG = true;
    private BluetoothAdapter mAdapter;
    @GuardedBy("INSTANCE_LOCK")
    private static BapBroadcastNativeInterface sInstance;
    private static final Object INSTANCE_LOCK = new Object();

    static {
        classInitNative();
    }

    @VisibleForTesting
    private BapBroadcastNativeInterface() {
        mAdapter = BluetoothAdapter.getDefaultAdapter();
        if (mAdapter == null) {
            Log.wtfStack(TAG, "No Bluetooth Adapter Available");
        }
    }

    /**
     * Get singleton instance.
     */
    public static BapBroadcastNativeInterface getInstance() {
        synchronized (INSTANCE_LOCK) {
            if (sInstance == null) {
                sInstance = new BapBroadcastNativeInterface();
            }
            return sInstance;
        }
    }
    /**
     * Initializes the native interface.
     *
     * @param maxConnectedAudioDevices maximum number of A2DP Sink devices that can be connected
     * simultaneously
     * @param codecConfigPriorities an array with the codec configuration
     * priorities to configure.
     */
    public void init(int maxBroadcast, BluetoothCodecConfig codecConfig, int mode) {
        initNative(maxBroadcast, codecConfig, mode);
    }

    /**
     * Cleanup the native interface.
     */
    public void cleanup() {
        cleanupNative();
    }

    /**
     * Sets a connected A2DP remote device as active.
     *
     * @param device the remote device
     * @return true on success, otherwise false.
     */
    public boolean enableBroadcast(BluetoothCodecConfig mCodecConfig) {
        Log.d(TAG, "enableBroadcast");
        return enableBroadcastNative(mCodecConfig);
    }
    //Move SM to IDLE
    public boolean disableBroadcast(int adv_id) {
        Log.d(TAG, "disableBroadcast");
        return disableBroadcastNative(adv_id);
    }
    //Remove ISO Data path for reconfiguration
    public boolean SetupAudioPath(boolean enable, int adv_id, int BIG_handle, int num_bises, int[] bises) {
        Log.d(TAG, "SetupAudioPath for BIG Handle: " + BIG_handle);
        return setupAudioPathNative(enable, adv_id, BIG_handle, num_bises, bises);
    }
    //Star/End Session
    public boolean setActiveDevice(boolean enable, int advID) {
        Log.d(TAG, "SetActiveDevice");
        return setActiveDeviceNative(enable, advID);
    }
    //Retrieve stored encryption key
    public String GetEncryptionKey() {
        Log.d(TAG, "GetEncryptionKey");
        return getEncryptionKeyNative();
    }
    //Set new encyption key
    public boolean SetEncryptionKey(boolean enabled, int length) {
        Log.d(TAG, "SetEncryptionKey");
        return setEncryptionKeyNative(enabled, length);
    }
    /**
     * Sets the codec configuration preferences.
     *
     * @param device the remote Bluetooth device
     * @param codecConfigArray an array with the codec configurations to
     * configure.
     * @return true on success, otherwise false.
     */
    //Restart session with new codec config
    public boolean setCodecConfigPreference(int adv_handle, BluetoothCodecConfig codecConfig) {
        Log.d(TAG, "setCodecConfigPreference");
        return setCodecConfigPreferenceNative(adv_handle, codecConfig);
    }
    private int translate_state_to_app(int event, int state) {
        if (event == BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_STATE_CHANGED) {
            switch(state) {
                 case BapBroadcastStackEvent.STATE_IDLE:
                     return BluetoothBapBroadcast.STATE_DISABLED;
                 case BapBroadcastStackEvent.STATE_CONFIGURED:
                     return BluetoothBapBroadcast.STATE_ENABLED;
                 case BapBroadcastStackEvent.STATE_STREAMING:
                     return BluetoothBapBroadcast.STATE_STREAMING;
                 default:
                    return BluetoothBapBroadcast.STATE_DISABLED;
            }
        } else if (event == BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_AUDIO_STATE_CHANGED) {
             switch(state) {
                 case BapBroadcastStackEvent.STATE_STOPPED:
                     return BluetoothBapBroadcast.STATE_NOT_PLAYING;
                 case BapBroadcastStackEvent.STATE_STARTED:
                     return BluetoothBapBroadcast.STATE_PLAYING;
                 default:
                     return BluetoothBapBroadcast.STATE_NOT_PLAYING;
             }
        }
        return BluetoothBapBroadcast.STATE_DISABLED;
    }
    private void sendMessageToService(BapBroadcastStackEvent event) {
        BapBroadcastService service = BapBroadcastService.getBapBroadcastService();
        if (service != null) {
            service.messageFromNative(event);
        } else {
            Log.w(TAG, "Event ignored, service not available: " + event);
        }
    }

    private void onBroadcastStateChanged(int adv_handle, int state) {
        BapBroadcastStackEvent event =
             new BapBroadcastStackEvent(BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_STATE_CHANGED);
        event.valueInt = translate_state_to_app(BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_STATE_CHANGED,state);
        event.advHandle = adv_handle;
        if (DBG) {
            Log.d(TAG, "onBroadcastStateChanged: " + event);
        }
        sendMessageToService(event);
    }

    private void onAudioStateChanged(int adv_handle, int state) {
        BapBroadcastStackEvent event =
             new BapBroadcastStackEvent(BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_AUDIO_STATE_CHANGED);
        event.valueInt = translate_state_to_app(BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_AUDIO_STATE_CHANGED,state);
        event.advHandle = adv_handle;
        if (DBG) {
            Log.d(TAG, "onAudioStateChanged: " + event);
        }
        sendMessageToService(event);
    }

    private void onEncryptionKeyGenerated(String key) {
        BapBroadcastStackEvent event =
            new BapBroadcastStackEvent(BapBroadcastStackEvent.EVENT_TYPE_ENC_KEY_GENERATED);
        event.key = key;
        if (DBG) {
            Log.d(TAG, "onEncryptionKeyGenerated: " + event);
        }
        sendMessageToService(event);
    }

    private void onCodecConfigChanged(int adv_handle, BluetoothCodecConfig newCodecConfig,
                                                 BluetoothCodecConfig[] codecCapabilities) {
        BapBroadcastStackEvent event =
               new BapBroadcastStackEvent(BapBroadcastStackEvent.EVENT_TYPE_CODEC_CONFIG_CHANGED);
        event.codecStatus = new BluetoothCodecStatus(newCodecConfig, codecCapabilities, codecCapabilities);
        event.advHandle = adv_handle;
        if (DBG) {
            Log.d(TAG, "onCodecConfigChanged: " + event);
        }
        sendMessageToService(event);
    }

    private void onSetupBIG(int setup, int adv_id, int big_handle, int num_bises, char[] bis_handles) {
        BapBroadcastStackEvent event = new BapBroadcastStackEvent(BapBroadcastStackEvent.EVENT_TYPE_SETUP_BIG);
        event.valueInt = setup;
        event.advHandle = adv_id;
        event.bigHandle = big_handle;
        event.NumBises = num_bises;
        if (DBG) {
            Log.d(TAG, "onSetupBIG: " + event);
        }
        sendMessageToService(event);
    }
    // Native methods that call into the JNI interface
    private static native void classInitNative();
    private native void initNative(int maxBroadcast, BluetoothCodecConfig codecConfig, int mode);
    private native void cleanupNative();
    private native boolean setActiveDeviceNative(boolean enable, int adv_id);
    private native boolean enableBroadcastNative(BluetoothCodecConfig codecConfig);
    private native boolean disableBroadcastNative(int adv_id);
    private native boolean setupAudioPathNative(boolean enable, int adv_id, int big_handle,
                                                         int num_bises, int[] bises);
    private native String getEncryptionKeyNative();
    private native boolean setEncryptionKeyNative(boolean enabled, int length);
    private native boolean setCodecConfigPreferenceNative(int adv_id, BluetoothCodecConfig codecConfig);

}


