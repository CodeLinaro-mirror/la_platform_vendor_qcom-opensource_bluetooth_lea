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
import com.android.bluetooth.cap.CapService;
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
    private DeviceVolume mBroadcast;
    private DeviceProfileMap dpm;
    private MediaAudio mMediaAudio;
    private static Context mContext;
    BroadcastReceiver mVolumeManagerReceiver;
    Map<String, Boolean> AbsVolumeSupport;

    public static final String CALL_VOLUME_MAP = "bluetooth_call_volume_map";
    public static final String MEDIA_VOLUME_MAP = "bluetooth_media_volume_map";
    public static final String BROADCAST_VOLUME_MAP = "bluetooth_broadcast_volume_map";
    public final String ACTION_SHUTDOWN = "android.intent.action.ACTION_SHUTDOWN";
    public final String ACTION_POWER_OFF = "android.intent.action.QUICKBOOT_POWEROFF";

    private VolumeManager() {
        mCall = new DeviceVolume(mContext, CALL_VOLUME_MAP);
        mMedia = new DeviceVolume(mContext, MEDIA_VOLUME_MAP);
        mBroadcast = new DeviceVolume(mContext, BROADCAST_VOLUME_MAP);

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
            VolumeManagerIntf.init(mVolumeManager);
        }

        return mVolumeManager;
    }

    public void cleanup() {
        Log.i(TAG, "cleanup");
        handleDeviceShutdown();
        synchronized (mVolumeManager) {
            mCall = null;
            mMedia = null;
            mBroadcast = null;
            mContext.unregisterReceiver(mVolumeManagerReceiver);
            mVolumeManagerReceiver = null;
            AbsVolumeSupport.clear();
            AbsVolumeSupport = null;
        }
    }

    public static VolumeManager get() {
        return mVolumeManager;
    }

    private DeviceVolume VolumeType(int mAudioType) {
        if(ApmConst.AudioFeatures.CALL_AUDIO == mAudioType) {
            return mCall;
        } else if(ApmConst.AudioFeatures.MEDIA_AUDIO == mAudioType) {
            return mMedia;
        } else if(ApmConst.AudioFeatures.BROADCAST_AUDIO == mAudioType) {
            return mBroadcast;
        }
        return null;
    }

    public int getConnectionMode(BluetoothDevice device) {
        CapService mCapService = CapService.getCapService();
        if(mCapService == null) {
            return -1;
        }
        return mCapService.getVcpConnMode(device);
    }

    public void setMediaAbsoluteVolume (Integer volume) {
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
            CapService mCapService = CapService.getCapService();
            if(mCapService != null) {
                mMedia.updateVolume(volume);
                mCapService.setAbsoluteVolume(mMedia.mDevice, volume);
            }
        }
    }

    public void updateMediaStreamVolume (Integer volume) {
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

    public void updateBroadcastVolume (BluetoothDevice device, int volume) {
        mBroadcast.updateVolume(device, volume);
        CapService mCapService = CapService.getCapService();
        BluetoothDevice mGroupDevice = mCapService.getGroup(device);
        mCapService.setAbsoluteVolume(mGroupDevice, volume);
        mBroadcast.updateVolume(mGroupDevice, volume);
    }

    public void setMute(BluetoothDevice device, boolean muteStatus) {
        CapService mCapService = CapService.getCapService();
        BluetoothDevice mGroupDevice = mCapService.getGroup(device);
        mCapService.setMute(mGroupDevice, muteStatus);
    }

    public void setCallVolume (Integer volume) {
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

    public int getConnectionState(BluetoothDevice device) {
        CapService mCapService = CapService.getCapService();
        return mCapService.getVcpConnState(device);
    }

    public void onConnStateChange(BluetoothDevice device, int state) {
    }

    public void onVolumeChange(Integer volume, Integer audioType, Boolean showUI) {
        int flag = showUI ? AudioManager.FLAG_SHOW_UI : 0;
        if(audioType == ApmConst.AudioFeatures.CALL_AUDIO){
            mCall.updateVolume(volume);
            /*TODO: Use call Audio instance here*/
            mMediaAudio.getAudioManager().setStreamVolume(AudioManager.STREAM_BLUETOOTH_SCO,
                    volume, flag);
        } else if(audioType == ApmConst.AudioFeatures.MEDIA_AUDIO) {
            mMedia.updateVolume(volume);
            mMediaAudio.getAudioManager().setStreamVolume(AudioManager.STREAM_MUSIC, volume,
                    flag | AudioManager.FLAG_BLUETOOTH_ABS_VOLUME);
        }
    }

    public void onVolumeChange(BluetoothDevice device, Integer volume, Integer audioType) {
        if ((VolumeType(audioType) == mCall && device.equals(mCall.mDevice)) ||
            (VolumeType(audioType) == mMedia && device.equals(mMedia.mDevice))) {
            onVolumeChange(volume, audioType, true);
        } else {
            mBroadcast.updateVolume(device, volume);
        }
    }

    public void onMuteStatusChange(BluetoothDevice device, boolean isMute, int audioType) {
    }


    public void onActiveDeviceChange(BluetoothDevice device, int audioType) {
        if(device == null) {
            synchronized(mVolumeManager) {
                if(VolumeType(audioType) != null)
                    VolumeType(audioType).reset();
            }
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

    /*Should be called by AVRCP and VCP after every connection*/
    public void setAbsoluteVolumeSupport(BluetoothDevice device, Boolean isSupported, Integer initVol) {
        setAbsoluteVolumeSupport(device, isSupported);
    }

    public void setAbsoluteVolumeSupport(BluetoothDevice device, Boolean isSupported) {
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

    public void saveVolume(Integer audioType) {
        VolumeType(audioType).saveVolume();
    }

    public int getSavedVolume(BluetoothDevice device, Integer audioType) {
        return VolumeType(audioType).getSavedVolume(device);
    }

    public int getActiveVolume(Integer audioType) {
        return VolumeType(audioType).mVolume;
    }

    public int getBassVolume(BluetoothDevice device) {
        CapService mCapService = CapService.getCapService();
        BluetoothDevice mGroupDevice = mCapService.getGroup(device);
        return mBroadcast.getVolume(mGroupDevice);
    }

    public boolean getMuteStatus(BluetoothDevice device) {
        CapService mCapService = CapService.getCapService();
        if(mCapService == null) {
            return false;
        }
        return mCapService.isVcpMute(device);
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
        mBroadcast.removeDevice(device);
    }

    void handleDeviceShutdown() {
        Log.i(TAG, "handleDeviceShutdown Save Volume start");
        if(mCall.mDevice != null) {
            mCall.saveVolume();
            mCall.reset();
        }
        if(mMedia.mDevice != null) {
            mMedia.saveVolume();
            mMedia.reset();
        }
        mBroadcast.saveVolume();
        Log.i(TAG, "handleDeviceShutdown Save Volume end");
    }

    class DeviceVolume {
        BluetoothDevice mDevice;
        int mVolume;
        int mProfile;
        boolean mSupportAbsoluteVolume;
        Map<String, Integer> mBassVolMap;

        Context mContext;
        private String mAudioTypeStr;
        public static final int SAFE_VOL = 7;
        public String mVolumeMap;

        DeviceVolume(Context context, String map) {
            this.reset();
            mContext = context;
            mVolumeMap = map;
            mSupportAbsoluteVolume = false;

            if(map == "bluetooth_call_volume_map") {
                 mAudioTypeStr = "Call";
            }
            else if(map == "bluetooth_media_volume_map") {
                mAudioTypeStr = "Media";
            }
            else {
                mAudioTypeStr = "Broadcast";
                mBassVolMap = new ConcurrentHashMap<String, Integer>();
            }
        }

        void updateDevice (BluetoothDevice device, int profile) {
            mDevice = device;
            mProfile = profile;

            mVolume = getSavedVolume(device);
            Log.i (TAG, "New " + mAudioTypeStr + " device: " + mDevice + " Vol: " + mVolume);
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

        void updateVolume (BluetoothDevice device, int volume) {
            if(mAudioTypeStr.equals("Broadcast")) {
                mBassVolMap.put(device.getAddress(), volume);
            }
        }
        int getVolume(BluetoothDevice device) {
            if(device == null) {
                Log.e (TAG, "Null Device passed");
                return 7;
            }
            if(mAudioTypeStr.equals("Broadcast")) {
                if(mBassVolMap.containsKey(device.getAddress())) {
                    return mBassVolMap.getOrDefault(device.getAddress(), 7);
                } else {
                    int mSavedVolume = getSavedVolume(device);
                    mBassVolMap.put(device.getAddress(), mSavedVolume);
                    return mSavedVolume;
                }
            }
            return 7;
        }
        private SharedPreferences getVolumeMap() {
            return mContext.getSharedPreferences(mVolumeMap, Context.MODE_PRIVATE);
        }

        public void saveVolume() {
            if(mAudioTypeStr.equals("Broadcast")) {
                saveBroadcastVolume();
                return;
            }

            if(mDevice == null) {
                Log.e (TAG, "saveVolume: No Device Active for " + mAudioTypeStr + ". Ignore");
                return;
            }

            SharedPreferences.Editor pref = getVolumeMap().edit();
            pref.putInt(mDevice.getAddress(), mVolume);
            pref.apply();
            Log.i (TAG, "Saved " + mAudioTypeStr + " Volume: " + mVolume + " for device: " + mDevice);
        }

        public void saveBroadcastVolume() {
            SharedPreferences.Editor pref = getVolumeMap().edit();
            for(Map.Entry<String, Integer> itr : mBassVolMap.entrySet()) {
                pref.putInt(itr.getKey(), itr.getValue());
            }
            pref.apply();
        }

        public void saveVolume(BluetoothDevice device) {
            if(device == null) {
                Log.e (TAG, "Null Device passed");
                return;
            }
            if(mAudioTypeStr.equals("Broadcast")) {
                int mVol = mBassVolMap.getOrDefault(device.getAddress(), 7);
                SharedPreferences.Editor pref = getVolumeMap().edit();
                pref.putInt(device.getAddress(), mVol);
                pref.apply();
            }
        }

        void removeDevice(BluetoothDevice device) {
            SharedPreferences.Editor pref = getVolumeMap().edit();
            pref.remove(device.getAddress());
            pref.apply();
        }

        void reset () {
            Log.i (TAG, "Reset " + mAudioTypeStr + " Device: " + mDevice);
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
