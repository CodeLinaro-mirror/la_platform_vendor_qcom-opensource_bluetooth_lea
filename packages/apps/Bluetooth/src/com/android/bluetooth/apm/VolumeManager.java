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

import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothA2dp;
import android.bluetooth.BluetoothHeadset;
import com.android.bluetooth.btservice.AdapterService;
import com.android.bluetooth.a2dp.A2dpService;
import com.android.bluetooth.avrcp.Avrcp_ext;
import com.android.bluetooth.hfp.HeadsetService;

import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.content.SharedPreferences;
import android.media.AudioManager;
import android.util.Log;

import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ConcurrentMap;
import java.util.Map;

public class VolumeManager {
    public static final String TAG = "APM: VolumeManager";
    private static VolumeManager mVolumeManager = null;
    private DeviceVolume mMedia;
    private DeviceVolume mCall;
    private DeviceProfileMap dpm;
    private MediaAudio mMediaAudio;
    private static Context mContext;
    BroadcastReceiver mVolumeManagerReceiver;
    Map<String, Boolean> AbsVolumeSupport;

    public static final String CALL_VOLUME_MAP = "bluetooth_call_volume_map";
    public static final String MEDIA_VOLUME_MAP = "bluetooth_media_volume_map";
    public final String ACTION_SHUTDOWN = "android.intent.action.ACTION_SHUTDOWN";
    public final String ACTION_POWER_OFF = "android.intent.action.QUICKBOOT_POWEROFF";

    private VolumeManager() {
        mCall = new DeviceVolume(mContext, CALL_VOLUME_MAP);
        mMedia = new DeviceVolume(mContext, MEDIA_VOLUME_MAP);

        dpm = DeviceProfileMap.getDeviceProfileMapInstance();
        mMediaAudio = MediaAudio.get();

        AbsVolumeSupport = new ConcurrentHashMap<String, Boolean>();

        mVolumeManagerReceiver = new VolumeManagerReceiver();
        IntentFilter filter = new IntentFilter();
        filter.addAction(AudioManager.VOLUME_CHANGED_ACTION);
        filter.addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED);
        filter.addAction(ACTION_SHUTDOWN);
        filter.addAction(ACTION_POWER_OFF);
        mContext.registerReceiver(mVolumeManagerReceiver, filter);
    }

    public static VolumeManager init (Context context) {
        mContext = context;

        if(mVolumeManager == null) {
            mVolumeManager = new VolumeManager();
        }

        return mVolumeManager;
    }

    public void cleanup() {
        mCall = null;
        mMedia = null;
        mContext.unregisterReceiver(mVolumeManagerReceiver);
        mVolumeManagerReceiver = null;
        AbsVolumeSupport.clear();
        AbsVolumeSupport = null;
    }

    public static VolumeManager get() {
        return mVolumeManager;
    }

    private DeviceVolume VolumeType(int mAudioType) {
        if(ApmConst.AudioFeatures.CALL_AUDIO == mAudioType) {
            return mCall;
        } else if(ApmConst.AudioFeatures.MEDIA_AUDIO == mAudioType) {
            return mMedia;
        }
        return null;
    }

    public void setMediaAbsoluteVolume (int volume) {
        if(mMedia.mDevice == null) {
            Log.e (TAG, "setMediaAbsoluteVolume: No Device Active for Media. Ignore");
            return;
        }
        mMedia.updateVolume(volume);

        if(ApmConst.AudioProfiles.AVRCP == mMedia.mProfile) {
            Avrcp_ext mAvrcp = Avrcp_ext.get();
            if(mAvrcp != null) {
                Log.i (TAG, "setMediaAbsoluteVolume: Updating new volume to AVRCP: " + volume);
                mAvrcp.setAbsoluteVolume(volume);
            }
        } else if(ApmConst.AudioProfiles.VCP == mMedia.mProfile) {
            // update CAP here
        }
    }

    public void updateMediaStreamVolume (int volume) {
        if(mMedia.mDevice == null) {
            Log.e (TAG, "updateMediaStreamVolume: No Device Active for Media. Ignore");
            return;
        }

        if(mMedia.mSupportAbsoluteVolume) {
            /* Ignore: Will update volume via API call */
            return;
        }
        mMedia.updateVolume(volume);
    }

    public void setCallVolume (int volume) {
        if(mCall.mDevice == null) {
            Log.e (TAG, "setCallVolume: No Device Active for Call. Ignore");
            return;
        }

        mCall.updateVolume(volume);
        if(ApmConst.AudioProfiles.HFP == mCall.mProfile) {
            // update HFP here
        } else if(ApmConst.AudioProfiles.VCP == mCall.mProfile) {
            // update CAP here
        }
    }

    public void onVolumeChange(int volume, int mAudioType, boolean showUI) {
        int flag = showUI ? AudioManager.FLAG_SHOW_UI : 0;
        if(mAudioType == ApmConst.AudioFeatures.CALL_AUDIO){
            mCall.updateVolume(volume);
            /*TODO: Use call Audio instance here*/
            mMediaAudio.getAudioManager().setStreamVolume(AudioManager.STREAM_BLUETOOTH_SCO,
                    volume, flag);
        } else if(mAudioType == ApmConst.AudioFeatures.MEDIA_AUDIO) {
            mMedia.updateVolume(volume);
            mMediaAudio.getAudioManager().setStreamVolume(AudioManager.STREAM_MUSIC, volume,
                    flag | AudioManager.FLAG_BLUETOOTH_ABS_VOLUME);
        }
    }

    public void onActiveDeviceChange(BluetoothDevice device, int audioType) {
        if(device == null) {
            VolumeType(audioType).reset();
        } else {
            int mProfile = dpm.getProfile(device, audioType == ApmConst.AudioFeatures.CALL_AUDIO?
                    ApmConst.AudioFeatures.CALL_VOLUME_CONTROL:ApmConst.AudioFeatures.MEDIA_VOLUME_CONTROL);
            DeviceVolume mDeviceVolume = VolumeType(audioType);
            mDeviceVolume.updateDevice(device, mProfile);
            if(mDeviceVolume.equals(mMedia)) {
                boolean isAbsSupported;
                isAbsSupported = AbsVolumeSupport.getOrDefault(device.getAddress(), false);
                mDeviceVolume.mSupportAbsoluteVolume = isAbsSupported;
                mMediaAudio.getAudioManager().avrcpSupportsAbsoluteVolume (
                        device.getAddress(), isAbsSupported);

                Log.i(TAG, "ActiveDeviceChange: Profile: " + mProfile + ". New Volume: " + mDeviceVolume.mVolume);
                setMediaAbsoluteVolume(mDeviceVolume.mVolume);
            }
        }
    }

    /*Should be called by AVRCP and VCP after every active device change*/
    public void setAbsoluteVolumeSupport(BluetoothDevice device, boolean isSupported) {
        Log.i(TAG, "setAbsoluteVolumeSupport device " + device);
        if(device == null)
            return;

        if(device.equals(mMedia.mDevice)) {
            mMedia.mSupportAbsoluteVolume = isSupported;
            mMediaAudio.getAudioManager().avrcpSupportsAbsoluteVolume (
                    device.getAddress(), isSupported);

            if(mMedia.mProfile == ApmConst.AudioProfiles.NONE) {
                mMedia.mProfile = dpm.getProfile(device, ApmConst.AudioFeatures.MEDIA_VOLUME_CONTROL);
                Log.i(TAG, "setAbsoluteVolumeSupport: Profile: " + mMedia.mProfile);
            }
        }
        AbsVolumeSupport.put(device.getAddress(), isSupported);
    }

    public void saveVolume(int audioType) {
        VolumeType(audioType).saveVolume();
    }

    public int getSavedVolume(BluetoothDevice device, int audioType) {
        return VolumeType(audioType).getSavedVolume(device);
    }

    public int getActiveVolume(int audioType) {
        return VolumeType(audioType).mVolume;
    }

    void handleDeviceUnbond(BluetoothDevice device) {
        if(device == mCall.mDevice) {
            mCall.reset();
        }
        if(device == mMedia.mDevice) {
            mMedia.reset();
        }

        mCall.removeDevice(device);
        mMedia.removeDevice(device);
    }

    void handleDeviceShutdown() {
        if(mCall.mDevice != null) {
            mCall.saveVolume();
            mCall.reset();
        }
        if(mMedia.mDevice != null) {
            mMedia.saveVolume();
            mMedia.reset();
        }
    }

    class DeviceVolume {
        BluetoothDevice mDevice;
        int mVolume;
        int mProfile;
        boolean mSupportAbsoluteVolume;

        Context mContext;
        private String mAudioTypeStr;
        public static final int SAFE_VOL = 7;
        public String mVolumeMap;

        DeviceVolume(Context context, String map) {
            this.reset();
            mContext = context;
            mVolumeMap = map;
            mSupportAbsoluteVolume = false;

            if(map == "bluetooth_call_volume_map")
                mAudioTypeStr = "Call";
            else
                mAudioTypeStr = "Media";
        }

        void updateDevice (BluetoothDevice device, int profile) {
            mDevice = device;
            mProfile = profile;

            mVolume = getSavedVolume(device);
        }

        int getSavedVolume (BluetoothDevice device) {
            int mSavedVolume;
            SharedPreferences pref = getVolumeMap();
            mSavedVolume = pref.getInt(device.getAddress(), SAFE_VOL);
            return mSavedVolume;
        }

        void updateVolume (int volume) {
            mVolume = volume;
        }

        private SharedPreferences getVolumeMap() {
            return mContext.getSharedPreferences(mVolumeMap, Context.MODE_PRIVATE);
        }

        public void saveVolume() {
            if(mDevice == null) {
                Log.e (TAG, "saveVolume: No Device Active for " + mAudioTypeStr + ". Ignore");
                return;
            }

            SharedPreferences.Editor pref = getVolumeMap().edit();
            pref.putInt(mDevice.getAddress(), mVolume);
            pref.apply();
        }

        void removeDevice(BluetoothDevice device) {
            SharedPreferences.Editor pref = getVolumeMap().edit();
            pref.remove(device.getAddress());
            pref.apply();
        }

        void reset () {
            mDevice = null;
            mVolume = SAFE_VOL;
            mProfile = ApmConst.AudioProfiles.NONE;
        }
    }

    private class VolumeManagerReceiver extends BroadcastReceiver {
        @Override
        public void onReceive(Context context, Intent intent) {
            String action = intent.getAction();
            if(action == null) 
                return;

            switch(action) {
                case AudioManager.VOLUME_CHANGED_ACTION:
                    int streamType = intent.getIntExtra(AudioManager.EXTRA_VOLUME_STREAM_TYPE, -1);
                    int volumeValue = intent.getIntExtra(AudioManager.EXTRA_VOLUME_STREAM_VALUE, 0);
                    if(streamType == AudioManager.STREAM_BLUETOOTH_SCO) {
                        setCallVolume(volumeValue);
                    } else {
                        updateMediaStreamVolume(volumeValue);
                    }
                    break;

                case BluetoothDevice.ACTION_BOND_STATE_CHANGED:
                    int state = intent.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE,
                            BluetoothDevice.ERROR);
                    BluetoothDevice device = intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
                    if(device == null)
                        return;

                    if(state == BluetoothDevice.BOND_NONE) {
                        handleDeviceUnbond(device);
                    }
                    break;

                case ACTION_SHUTDOWN:
                case ACTION_POWER_OFF:
                    handleDeviceShutdown();
                    break;
            }
        }
    }
}
