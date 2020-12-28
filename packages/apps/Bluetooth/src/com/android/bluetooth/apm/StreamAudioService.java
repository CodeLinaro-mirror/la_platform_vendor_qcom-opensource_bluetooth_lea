/*
 * Copyright (c) 2020, The Linux Foundation. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
       * Redistributions of source code must retain the above copyright
         notice, this list of conditions and the following disclaimer.
       * Redistributions in binary form must reproduce the above
         copyright notice, this list of conditions and the following
         disclaimer in the documentation and/or other materials provided
         with the distribution.
       * Neither the name of The Linux Foundation nor the names of its
         contributors may be used to endorse or promote products derived
         from this software without specific prior written permission.
 *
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
 **************************************************************************/

package com.android.bluetooth.apm;

import static com.android.bluetooth.Utils.enforceBluetoothPermission;
import static com.android.bluetooth.Utils.enforceBluetoothPrivilegedPermission;

import android.bluetooth.BluetoothCodecConfig;
import android.bluetooth.BluetoothCodecStatus;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.IBluetoothVcp;

import android.os.Binder;
import android.os.HandlerThread;
import android.os.Handler;
import android.os.Message;
import android.os.SystemProperties;
import android.util.Log;

import com.android.bluetooth.btservice.AdapterService;
import com.android.bluetooth.btservice.ProfileService;
import com.android.bluetooth.cap.CapService;

public class StreamAudioService extends ProfileService {
    private static final boolean DBG = true;
    private static final String TAG = "APM: StreamAudioService:";
    public static final int LE_AUDIO_UNICAST = 25;

    public static final String CoordinatedAudioServiceName = "com.android.bluetooth.cap.CapService";
    public static final int COORDINATED_AUDIO_UNICAST = CapService.CAP_AUDIO_UNICAST;

    private static StreamAudioService sStreamAudioService;
    private ActiveDeviceManagerService mActiveDeviceManager;
    private MediaAudio mMediaAudio;
    private VolumeManager mVolumeManager;

    @Override
    protected void create() {
        Log.i(TAG, "create()");
    }

    @Override
    protected boolean start() {
        if(sStreamAudioService != null) {
            Log.i(TAG, "StreamAudioService already started");
            return true;
        }
        Log.i(TAG, "start()");

        ApmConst.setLeAudioEnabled(true);
        ApmConstIntf.init();

        setStreamAudioService(this);

        mActiveDeviceManager = ActiveDeviceManagerService.get(this);
        mMediaAudio = MediaAudio.init(this);

        DeviceProfileMap dpm = DeviceProfileMap.getDeviceProfileMapInstance();
        dpm.init(this);
        CallAudio mCallAudio = CallAudio.init(this);

        mVolumeManager = VolumeManager.init(this);

        Log.i(TAG, "start() complete");
        return true;
    }

    @Override
    protected boolean stop() {
        if (sStreamAudioService == null) {
            Log.w(TAG, "stop() called before start()");
            return true;
        }

        mVolumeManager.cleanup();
        setStreamAudioService(null);

        DeviceProfileMap dMap = DeviceProfileMap.getDeviceProfileMapInstance();
        dMap.cleanup();
        return true;
        
    }

    @Override
    protected void cleanup() {
        Log.i(TAG, "cleanup()");
    }

    public boolean connectLeStream(BluetoothDevice device, int role) {
        CapService mCapService = CapService.getCapService();
        return mCapService.connect(device, 1, 2, 1); // TODO
    }

    public boolean disconnectLeStream(BluetoothDevice device, boolean callAudio, boolean mediaAudio) {
        CapService mCapService = CapService.getCapService();
        return mCapService.disconnect(device, 1);
    }

    public int setActiveDevice(BluetoothDevice device, int profile, boolean playReq) {
        CapService mCapService = CapService.getCapService();
        return mCapService.setActiveDevice(device, 1, playReq);
    }

    public void setCodecConfig(BluetoothDevice device, String codecID, int channelMode) {
        CapService mCapService = CapService.getCapService();
        mCapService.ChangeCodecConfigPreference(device, codecID);
    }

    public BluetoothDevice getDeviceGroup(BluetoothDevice device){
        CapService mCapService = CapService.getCapService();
        return mCapService.getGroup(device);
    }

    public void onConnectionStateChange(BluetoothDevice device, int state, int audioType, boolean primeDevice) {
        MediaAudio mMediaAudio = MediaAudio.get();
        int profile = ApmConst.AudioFeatures.MAX_AUDIO_FEATURES;
        if(audioType == ApmConst.AudioFeatures.CALL_AUDIO) {

        } else if(audioType == ApmConst.AudioFeatures.MEDIA_AUDIO) {
            mMediaAudio.onConnStateChange(device, state, ApmConst.AudioProfiles.BAP_MEDIA, primeDevice);
        }
    }

    public void onStreamStateChange(BluetoothDevice device, int state, int audioType) {
        MediaAudio mMediaAudio = MediaAudio.get();
        if(audioType == ApmConst.AudioFeatures.MEDIA_AUDIO);
            mMediaAudio.onStreamStateChange(device, state);
    }

    public void onMediaCodecConfigChange(BluetoothDevice device, BluetoothCodecStatus codecStatus, int audioType) {
        MediaAudio mMediaAudio = MediaAudio.get();
        mMediaAudio.onCodecConfigChange(device, codecStatus, ApmConst.AudioProfiles.BAP_MEDIA);
    }

    public int getVcpConnState(BluetoothDevice device) {
        return mVolumeManager.getConnectionState(device);
    }

    public int getConnectionMode(BluetoothDevice device) {
        return mVolumeManager.getConnectionMode(device);
    }

    public void setAbsoluteVolume(BluetoothDevice device, int volume) {
        mVolumeManager.updateBroadcastVolume(device, volume);
    }

    public int getAbsoluteVolume(BluetoothDevice device) {
        return mVolumeManager.getBassVolume(device);
    }

    public void setMute(BluetoothDevice device, boolean muteStatus) {
        mVolumeManager.setMute(device, muteStatus);
    }

    public boolean isMute(BluetoothDevice device) {
        return mVolumeManager.getMuteStatus(device);
    }

    @Override
    protected IProfileServiceBinder initBinder() {
        return new LeAudioUnicastBinder(this);
    }

    private static class LeAudioUnicastBinder extends IBluetoothVcp.Stub implements IProfileServiceBinder {

        StreamAudioService mService;
        LeAudioUnicastBinder(StreamAudioService service) {
            mService = service;
        }

        @Override
        public void cleanup() {
        }

        @Override
        public int getConnectionState(BluetoothDevice device) {
            if(mService == null)
                return BluetoothProfile.STATE_DISCONNECTED;
            return mService.getVcpConnState(device);
        }

        @Override
        public int getConnectionMode(BluetoothDevice device) {
            if(mService != null) {
                return mService.getConnectionMode(device);
            }
            return 0;
        }

        @Override
        public void setAbsoluteVolume(BluetoothDevice device, int volume) {
            if(mService != null) {
                mService.setAbsoluteVolume(device, volume);
            }
        }

        @Override
        public int getAbsoluteVolume(BluetoothDevice device) {
            if(mService == null)
                return 7;
            return mService.getAbsoluteVolume(device);
        }

        @Override
        public void setMute (BluetoothDevice device, boolean enableMute) {
            if(mService != null) {
                mService.setMute(device, enableMute);
            }
        }

        @Override
        public boolean isMute(BluetoothDevice device) {
            if(mService != null) {
                return mService.isMute(device);
            }
            return false;
        }
    }

    public static StreamAudioService getStreamAudioService() {
        return sStreamAudioService;
    }

    private static synchronized void setStreamAudioService(StreamAudioService instance) {
        if (DBG) {
            Log.d(TAG, "setStreamAudioService(): set to: " + instance);
        }
        sStreamAudioService = instance;
    }
}
