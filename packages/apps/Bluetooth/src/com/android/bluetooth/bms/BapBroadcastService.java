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

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothBapBroadcast;
import android.bluetooth.BluetoothA2dp;
import android.bluetooth.BluetoothCodecConfig;
import android.bluetooth.BluetoothCodecStatus;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothUuid;
import android.bluetooth.IBluetoothBapBroadcast;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioManager;
import android.os.HandlerThread;
import android.util.Log;
import android.util.StatsLog;
import java.nio.charset.Charset;
import java.nio.charset.StandardCharsets;

import android.os.Handler;
import android.os.Message;
import android.os.HandlerThread;
import android.os.Looper;
import android.os.SystemClock;
import android.os.SystemProperties;

import com.android.bluetooth.BluetoothMetricsProto;
import com.android.bluetooth.Utils;
import com.android.bluetooth.avrcp.Avrcp;
import com.android.bluetooth.avrcp.Avrcp_ext;
import com.android.bluetooth.avrcp.AvrcpTargetService;
import com.android.bluetooth.a2dp.A2dpService;
import com.android.bluetooth.btservice.AdapterService;
import com.android.bluetooth.btservice.MetricsLogger;
import com.android.bluetooth.btservice.ProfileService;
import com.android.bluetooth.btservice.ServiceFactory;
import com.android.bluetooth.ba.BATService;
import com.android.bluetooth.gatt.GattService;
import com.android.internal.annotations.GuardedBy;
import com.android.internal.annotations.VisibleForTesting;

import android.bluetooth.BluetoothGatt;
import android.bluetooth.le.AdvertiseCallback;
import android.bluetooth.le.AdvertiseData;
import android.bluetooth.le.AdvertiseSettings;
import android.bluetooth.le.AdvertisingSet;
import android.bluetooth.le.AdvertisingSetCallback;
import android.bluetooth.le.AdvertisingSetParameters;
import android.bluetooth.le.BluetoothLeAdvertiser;
import android.bluetooth.le.PeriodicAdvertisingParameters;
import android.media.MediaMetadata;

import java.io.ByteArrayOutputStream;
import java.util.ArrayList;
import java.util.Arrays;
import java.util.List;
import java.util.Objects;
import java.util.concurrent.ConcurrentHashMap;
import java.util.concurrent.ConcurrentMap;
import java.util.UUID;
import java.util.HashMap;
import android.os.ParcelUuid;
import java.io.IOException;

import com.android.bluetooth.apm.ActiveDeviceManagerService;
import com.android.bluetooth.apm.ApmConst;
import com.android.bluetooth.apm.DeviceProfileMap;
import com.android.bluetooth.apm.MediaAudio;

/**
 * Provides Bluetooth BapBroadcast profile, as a service in the Bluetooth application.
 * @hide
 */
public class BapBroadcastService extends ProfileService {
    private static final boolean DBG = true;
    private static final boolean VDBG = true;
    private static final String TAG = "BapBroadcastService";
    private final Object mBapBroadcastLock = new Object();
    private static BapBroadcastService sBapBroadcastService;
    private AdapterService mAdapterService;
    @VisibleForTesting
    BapBroadcastNativeInterface mBapBroadcastNativeInterface;
    @VisibleForTesting
    ServiceFactory mFactory = new ServiceFactory();
    private AudioManager mAudioManager;
    int mBroadcastState = BluetoothBapBroadcast.STATE_DISABLED;
    int mBroadcastAudioState = BluetoothBapBroadcast.STATE_NOT_PLAYING;
    private String mEncryptionString;
    private byte[] mEncKey = new byte[16];
    private byte [] BigBroadcastCode = new byte [16];
    private boolean mEncryptionEnabled = true;
    private boolean mPartialSimulcast = false;//dual quality simulcast
    private boolean mEncKeyRefreshed = false;
    private int mEncryptionLength =16;
    private int mDefaultEncryptionLength = 16;
    private int [] bis_handles;
    private int mBIGHandle = -1;
    private int mNumBises = -1;
    private int mNumSubGrps = 1;
    private boolean goingDown = false;
    private boolean mIsAdvertising = false;
    private BapBroadcastMessageHandler mHandler;
    private AdvertisingSetCallback mCallback;
    private AdvertisingSet mAdvertisingSet;
    List <BapBisInfo> mBapBisInfo;
    private String mAdvAddress;
    private int mAdvAddressType;
    private BluetoothLeAdvertiser mAdvertiser;
    private BluetoothCodecStatus mCodecStatus;
    private BluetoothCodecConfig mCodecConfig;
    private BluetoothCodecConfig mHapCodecConfig;
    private BapCodecConfig mBapCodecConfig;
    private BroadcastAdvertiser mBroadcastAdvertiser;
    private int mBapConfigSettings;
    private BluetoothAdapter mBluetoothAdapter;
    private BluetoothDevice mBapBADevice = null;
    private boolean mBapBADeviceIsActive = false;
    TrackMetadata mTrackMetadata;
    private String mBapBAAddress = "FA:CE:FA:CE:FA:CE";
    ActiveDeviceManagerService mActiveDeviceManager;
    public static UUID BROADCAST_AUDIO_UUID = UUID.fromString("00008FDD-0000-1000-8000-00805F9B34FB");
    public static UUID BASIC_AUDIO_UUID = UUID.fromString("00008FDC-0000-1000-8000-00805F9B34FB");
    private BapBase mBapBase;
    private MediaAudio mMediaAudio;
    private boolean new_codec_id = false;
    List <String> broadcast_supported_config = new ArrayList<String>(List.of("16_2", "24_2", "48_1", "48_2", "48_3", "48_4", "48_5", "48_6"));
    private static final int MSG_ENABLE_BROADCAST = 1;
    private static final int MSG_DISABLE_BROADCAST = 2;
    private static final int MSG_SET_ENCRYPTION_KEY = 3;
    private static final int MSG_GET_ENCRYPTION_KEY = 4;
    private static final int MSG_SET_BROADCAST_ACTIVE = 5;
    private static final int MSG_UPDATE_BROADCAST_ADV_SET = 6;
    private static final int MSG_ADV_DATA_SET = 7;
    private static final int MSG_SET_AUDIO_PATH = 8;
    private static final int MSG_RESET_ENCRYPTION_FLAG_TIMEOUT = 9;
    private static final int MSG_FROM_NATIVE_CODEC_STATE = 10;
    private static final int MSG_FROM_NATIVE_BROADCAST_STATE = 11;
    private static final int MSG_FROM_NATIVE_ENCRYPTION_KEY = 12;
    private static final int MSG_FROM_NATIVE_BROADCAST_AUDIO_STATE = 13;
    private static final int MSG_FROM_NATIVE_SETUP_BIG = 14;
    private static final int MSG_UPDATE_BROADCAST_STATE = 15;
    @Override
    protected IProfileServiceBinder initBinder() {
        return new BluetoothBapBroadcastBinder(this);
    }

    @Override
    protected void create() {
        Log.i(TAG, "create()");
    }

    @Override
    protected boolean start() {
        Log.i(TAG, "start()");
        if (sBapBroadcastService != null) {
            Log.w(TAG, "BapBroadcastervice is already running");
            return true;
        }
        if (mHandler != null)
            mHandler = null;
        mAdapterService = Objects.requireNonNull(AdapterService.getAdapterService(),
            "AdapterService cannot be null when A2dpService starts");

        mBapBroadcastNativeInterface = Objects.requireNonNull(mBapBroadcastNativeInterface.getInstance(),
            "BapBroadcastNativeInterface cannot be null when BapBroadcastService starts");
        mAudioManager = (AudioManager) getSystemService(Context.AUDIO_SERVICE);
            Objects.requireNonNull(mAudioManager,
            "AudioManager cannot be null when A2dpService starts");
        HandlerThread thread = new HandlerThread("BapBroadcastHandler");
        mBapConfigSettings = SystemProperties.getInt("persist.vendor.btstack.bap_ba_setting", 8);
        mBapCodecConfig = new BapCodecConfig();
        String PartialSimulcast = SystemProperties.get("persist.vendor.btstack.partial_simulcast");
        if (!PartialSimulcast.isEmpty() && "true".equals(PartialSimulcast)) {
            mPartialSimulcast = true;
            mNumSubGrps = 2;
            mNumBises = 4;
            //mHapCodecConfig = new BapCodecConfig(mPartialSimulcast);
        }
        String mNewCodecId = SystemProperties.get("persist.vendor.btstack.new_lc3_id");
        if (mNewCodecId.isEmpty() || "true".equals(mNewCodecId)) {
            new_codec_id = true;
        }
        int offload_mode = 1; //offload
        mBapBroadcastNativeInterface.init(1, mCodecConfig,offload_mode);
        thread.start();
        IntentFilter filter = new IntentFilter();
        filter.addAction(BluetoothAdapter.ACTION_STATE_CHANGED);
        mAdapterService.registerReceiver(mBroadcastReceiver, filter);
        Looper looper = thread.getLooper();
        mHandler = new BapBroadcastMessageHandler(looper);
        mBluetoothAdapter = BluetoothAdapter.getDefaultAdapter();
        mBapBase = new BapBase();
        mBapBisInfo = new ArrayList<>();
        //mBroadcastAdvertiser = new BroadcastAdvertiser();
        setBapBroadcastService(this);
        mBapBADevice = mAdapter.getRemoteDevice(mBapBAAddress);
        mTrackMetadata = new TrackMetadata(null);

        mActiveDeviceManager = ActiveDeviceManagerService.get(this);
        DeviceProfileMap dpm = DeviceProfileMap.getDeviceProfileMapInstance();
        dpm.profileConnectionUpdate(mBapBADevice, ApmConst.AudioFeatures.BROADCAST_AUDIO, ApmConst.AudioProfiles.BROADCAST_LE, true);

        //Get current codec and call native init
        return true;
    }
    private void initialize_advertiser() {
        Log.d(TAG,"initalize_advertiser");
        mBroadcastAdvertiser = new BroadcastAdvertiser();
        GetEncryptionKeyFromNative();
    }
    private void startAdvTest() {
        //Log.d(TAG,"startAdvTest!!!");
        boolean ba_test = SystemProperties.getBoolean("persist.vendor.btstack.batest",false);
        if (ba_test) {
            Log.d(TAG,"startAdvTest!!!");
            EnableBapBroadcast(null);
        }
    }
    private BroadcastReceiver mBroadcastReceiver = new BroadcastReceiver() {
        @Override
        public void onReceive(Context context, Intent intent) {
            String action = intent.getAction();
            if (action.equals(BluetoothAdapter.ACTION_STATE_CHANGED)) {
               int state = intent.getIntExtra(BluetoothAdapter.EXTRA_STATE,BluetoothAdapter.ERROR);
               Log.d(TAG,"action: " + action + " state: " + state);
               if (state == BluetoothAdapter.STATE_ON) {
                   initialize_advertiser();
                   startAdvTest();
               } else if (state == BluetoothAdapter.STATE_TURNING_OFF) {
                   cleanup_broadcast();
               }
            }
        }
    };
    @Override
    protected boolean stop() {
        Log.i(TAG, "stop()");
        if (sBapBroadcastService == null) {
            Log.w(TAG, "stop() called before start()");
            return true;
        }
        notifyBroadcastEnabled(false);
        if (mIsAdvertising) {
           mBroadcastAdvertiser.stopBapBroadcastAdvertising();
        }
        mAdapterService = null;
        mBapBroadcastNativeInterface = null;
        mAudioManager = null;
        Looper looper = mHandler.getLooper();
        if (looper != null) {
            looper.quit();
        }
        setBapBroadcastService(null);
        return true;
    }

    @Override
    protected void cleanup() {
        Log.i(TAG, "cleanup()");
    }
    public static synchronized BapBroadcastService getBapBroadcastService() {
        if (sBapBroadcastService == null) {
            Log.w(TAG, "getBapBroadcastService(): service is null");
            return null;
        }
        if (!sBapBroadcastService.isAvailable()) {
            Log.w(TAG, "getBapBroadcastService(): service is not available");
            return null;
        }
        return sBapBroadcastService;
    }

    /** Handles BapBroadcast messages. */
    private final class BapBroadcastMessageHandler extends Handler {
        private BapBroadcastMessageHandler(Looper looper) {
            super(looper);
        }
        @Override
        public void handleMessage(Message msg) {
            Log.v(TAG, "BapBroadcastMessageHandler: received message=" + msg.what);
            int prev_state;
            switch (msg.what) {
                case MSG_ENABLE_BROADCAST:
                    //int prev_state;
                    synchronized (mBapBroadcastLock) {
                        if (VDBG) {
                            Log.i(TAG, "Setting broadcast state to ENABLING");
                        }
                        prev_state = mBroadcastState;
                        mBroadcastState = BluetoothBapBroadcast.STATE_ENABLING;
                    }
                    //start adv
                    broadcastState(mBroadcastState, prev_state);
                    mBapBroadcastNativeInterface.enableBroadcast(mCodecConfig);
                    mBroadcastAdvertiser.startBapBroadcastAdvertising();
                  break;
                case MSG_DISABLE_BROADCAST:
                    //int prev_state;
                    goingDown = true;
                    if (!mIsAdvertising) {
                        Log.e(TAG, "Broadcast is not advertising");
                        break;
                    }
                    synchronized(mBapBroadcastLock) {
                        if (VDBG) {
                            Log.i(TAG,"Disabling bap broadcast, setting state to DISABLING");
                        }
                        prev_state = mBroadcastState;
                        mBroadcastState = BluetoothBapBroadcast.STATE_DISABLING;
                    }
                    broadcastState(mBroadcastState, prev_state);
                    mBapBroadcastNativeInterface.disableBroadcast(mAdvertisingSet.getAdvertiserId());
                    //mBroadcastAdvertiser.stopBapBroadcastAdvertising();
                  break;
                case MSG_SET_ENCRYPTION_KEY:
                    //int length = msg.arg1;
                    mBapBroadcastNativeInterface.SetEncryptionKey(mEncryptionEnabled, mEncryptionLength);
                    if (mEncryptionLength == 0) {
                        for(int i = 0; i < mDefaultEncryptionLength; i++) {
                            BigBroadcastCode[i] = 0x00;
                        }
                        broadcastEncryptionkeySet();
                    }
                  break;
                case MSG_GET_ENCRYPTION_KEY: {
                    mEncryptionString = mBapBroadcastNativeInterface.GetEncryptionKey();
                    if (mEncryptionString == null) {
                        Log.e(TAG,"MSG_GET_ENCRYPTION_KEY: mEncryptionString null");
                        for (int i = 0; i < mDefaultEncryptionLength; i++) {
                             BigBroadcastCode[i] = 0x00;
                        }
                    }
                    mEncKey= mEncryptionString.getBytes();
                    Log.i(TAG, "mEncryptionString: " + mEncryptionString);
                    System.arraycopy(mEncKey, 0, BigBroadcastCode, 0, mEncKey.length);
                    if (mEncKey.length < mDefaultEncryptionLength) {
                        for (int i = mEncKey.length; i < mDefaultEncryptionLength; i++) {
                            BigBroadcastCode[i] = 0x00;
                        }
                    }
                    for (int i = 0;i < mDefaultEncryptionLength/2; i++) {
                        byte temp = BigBroadcastCode[i];
                        BigBroadcastCode[i] = BigBroadcastCode[(mDefaultEncryptionLength -1) - i];
                        BigBroadcastCode[(mDefaultEncryptionLength -1) - i] = temp;
                    }
                    for (int i = 0; i < 16; i++) {
                        Log.i(TAG,"BigBroadcastCode["+ i + "] = " + BigBroadcastCode[i]);
                    }
                    //TODO: Stub to test encryption key creation, to be removed
                    //Log.i(TAG,"calling setencryptionkey");
                    //mBapBroadcastNativeInterface.SetEncryptionKey(4);
                    broadcastEncryptionkeySet();
                  }
                  break;
                case MSG_UPDATE_BROADCAST_ADV_SET:
                  break;
                case MSG_SET_BROADCAST_ACTIVE:
                  // Call native layer to set broadcast active
                    //mBapBroadcastNativeInterface.setActiveDevice(true, mAdvertisingSet.getAdvertiserId());
                    //setActiveDevice(mBapBADevice);
                    notifyBroadcastEnabled(true);
                  break;
                case MSG_RESET_ENCRYPTION_FLAG_TIMEOUT:
                    Log.i(TAG,"Setting mEncKeyRefreshed to false");
                    mEncKeyRefreshed = false;
                  break;
                case MSG_FROM_NATIVE_BROADCAST_STATE:
                    synchronized(mBapBroadcastLock) {
                          prev_state = mBroadcastState;
                          mBroadcastState = msg.arg1;
                          if (VDBG) {
                              Log.i(TAG,"New broadcast state: " + mBroadcastState);
                          }
                    }
                    if (mBroadcastState == BluetoothBapBroadcast.STATE_DISABLED) {
                        if (goingDown) {
                            notifyBroadcastEnabled(false);
                        }
                        mBIGHandle = -1;
                        mBroadcastAdvertiser.stopBapBroadcastAdvertising();
                        break;
                    }
                    if (prev_state != mBroadcastState)
                        broadcastState(mBroadcastState, prev_state);
                  break;
                case MSG_ADV_DATA_SET:
                    synchronized (mBapBroadcastLock) {
                        if (VDBG) {
                            Log.i(TAG, "Setting broadcast state to ENABLING");
                        }
                        prev_state = mBroadcastState;
                        mBroadcastState = BluetoothBapBroadcast.STATE_ENABLED;
                    }
                    broadcastState(mBroadcastState, prev_state);
                  break;
                case MSG_SET_AUDIO_PATH:
                  //mBapBroadcastNativeInterface.SetupAudioPath(true,mAdvertisingSet.getAdvertiserId(),mBIGHandle,mNumBises,bis_handles);
                  break;
                case MSG_FROM_NATIVE_CODEC_STATE:
                    mCodecStatus = (BluetoothCodecStatus)msg.obj;
                    if (IsCodecConfigChanged(mCodecStatus.getCodecConfig())) {
                        mBapCodecConfig.updateBapCodecConfig(mCodecStatus.getCodecConfig());
                        mBapBase.populateBase();
                        mBroadcastAdvertiser.updatePAwithBase();
                    }
                    broadcastCodecConfig(mCodecStatus);
                    mMediaAudio = MediaAudio.get();
                    mMediaAudio.onCodecConfigChange(mBapBADevice, mCodecStatus, ApmConst.AudioProfiles.BROADCAST_LE);
                  break;
                case MSG_FROM_NATIVE_ENCRYPTION_KEY: {
                    mEncryptionString = (String)msg.obj;
                    Log.d(TAG,"mEncryptionString: " + mEncryptionString);
                    mEncKey= mEncryptionString.getBytes();
                    System.arraycopy(mEncKey, 0, BigBroadcastCode, 0, mEncKey.length);
                    if (mEncKey.length < mDefaultEncryptionLength) {
                        for (int i = mEncKey.length; i < mDefaultEncryptionLength; i++) {
                            BigBroadcastCode[i] = 0x00;
                        }
                    }
                    for (int i = 0; i < mEncKey.length; i++) {
                        Log.d(TAG,"mEnc[" + i +"] = " + mEncKey[i]);
                    }
                    for (int i = 0;i < mDefaultEncryptionLength/2; i++) {
                        byte temp = BigBroadcastCode[i];
                        BigBroadcastCode[i] = BigBroadcastCode[(mDefaultEncryptionLength - 1) - i];
                        BigBroadcastCode[(mDefaultEncryptionLength - 1) - i] = temp;
                    }
                    //Broadcast encyption key set
                    broadcastEncryptionkeySet();
                  }
                  break;
                case MSG_FROM_NATIVE_SETUP_BIG:
                    int setup = msg.arg1;
                    boolean set = (setup == 1);
                    if (set) {
                        Log.d(TAG, "BIG created: " + mBIGHandle + "with no of bises: " + mNumBises);
                        mNumBises = mNumBises * mNumSubGrps;
                        mBapBase.populateBase();
                        mBroadcastAdvertiser.updatePAwithBase();
                    } else {
                        Log.d(TAG, "BIG terminated");
                        mBIGHandle = -1;
                        //Clean up mBapBisInfo List
                        mBapBisInfo.clear();
                    }
                    break;
                case MSG_FROM_NATIVE_BROADCAST_AUDIO_STATE:
                    int prevState = mBroadcastAudioState;
                    mBroadcastAudioState = msg.arg1;
                    if (prevState != mBroadcastAudioState)
                        broadcastAudioState(mBroadcastAudioState, prevState);
                    break;
                case MSG_UPDATE_BROADCAST_STATE:
                    prev_state = msg.arg1;
                    mBroadcastState = BluetoothBapBroadcast.STATE_DISABLED;
                    Log.d(TAG,"MSG_UPDATE_BROADCAST_STATE");
                    broadcastState(mBroadcastState, prev_state);
                    break;
                default:
                  Log.e(TAG,"unknown message msg.what = " + msg.what);
                  break;
            }
            Log.d(TAG,"Exit handleMessage");
        }
    }

    private void broadcastState(int state, int prev_state) {
        if (DBG) {
            Log.d(TAG, "Broadcasting broadcastState: " + state);
        }
        Intent intent = new Intent(BluetoothBapBroadcast.ACTION_BAP_BROADCAST_STATE_CHANGED);
        intent.putExtra(BluetoothProfile.EXTRA_PREVIOUS_STATE, prev_state);
        intent.putExtra(BluetoothProfile.EXTRA_STATE, state);
        sendBroadcast(intent, ProfileService.BLUETOOTH_PERM);
    }
    private void broadcastCodecConfig(BluetoothCodecStatus codecStatus) {
        if (DBG) {
            Log.d(TAG, "Broacasting broadcastCodecConfig" + codecStatus);
        }
        Intent intent = new Intent(BluetoothA2dp.ACTION_CODEC_CONFIG_CHANGED);
        intent.putExtra(BluetoothCodecStatus.EXTRA_CODEC_STATUS, codecStatus);
        intent.putExtra(BluetoothDevice.EXTRA_DEVICE, mBapBADevice);
        intent.addFlags(Intent.FLAG_RECEIVER_REGISTERED_ONLY_BEFORE_BOOT
                        | Intent.FLAG_RECEIVER_INCLUDE_BACKGROUND);
        //sendBroadcast(intent, A2dpService.BLUETOOTH_PERM);
    }

    private void broadcastEncryptionkeySet() {
        if (DBG) {
            Log.d(TAG, "broadcastEncryptionkeySet");
        }
        Intent intent = new Intent(BluetoothBapBroadcast.ACTION_BAP_BROADCAST_ENCRYPTION_KEY_GENERATED);
        intent.addFlags(Intent.FLAG_RECEIVER_REGISTERED_ONLY_BEFORE_BOOT
                        | Intent.FLAG_RECEIVER_INCLUDE_BACKGROUND);
        sendBroadcast(intent, ProfileService.BLUETOOTH_PERM);
    }

    private void broadcastAudioState(int newState, int prevState) {
        Log.d(TAG, "broadcastAudioState: State:" + audioStateToString(prevState)
                + "->" + audioStateToString(newState));
        Intent intent = new Intent(BluetoothBapBroadcast.ACTION_BAP_BROADCAST_AUDIO_STATE_CHANGED);
        intent.putExtra(BluetoothProfile.EXTRA_PREVIOUS_STATE, prevState);
        intent.putExtra(BluetoothProfile.EXTRA_STATE, newState);
        intent.addFlags(Intent.FLAG_RECEIVER_REGISTERED_ONLY_BEFORE_BOOT);
        sendBroadcast(intent, ProfileService.BLUETOOTH_PERM);
    }

    private static String audioStateToString(int state) {
        switch (state) {
            case BluetoothBapBroadcast.STATE_PLAYING:
                return "PLAYING";
            case BluetoothBapBroadcast.STATE_NOT_PLAYING:
                return "NOT_PLAYING";
            default:
                break;
        }
        return Integer.toString(state);
    }
    private boolean IsCodecConfigChanged(BluetoothCodecConfig config) {
        return (mCodecConfig.getSampleRate() != config.getSampleRate() ||
                mCodecConfig.getChannelMode() != config.getChannelMode() ||
                mCodecConfig.getCodecSpecific1() != config.getCodecSpecific1());
    }
    private boolean isCodecValid(BluetoothCodecConfig mCodecConfig) {
        if (mCodecConfig.getCodecType() != BluetoothCodecConfig.SOURCE_CODEC_TYPE_LC3) {
            return false;
        }
        return true;
    }

    private boolean isCodecConfigValid(String config_id) {
        if (broadcast_supported_config.contains(config_id)) {
            Log.d(TAG,"isCodecConfigValid: config supported");
            return true;
        }
        Log.d(TAG,"isCodecConfigValid: config not supported");
        return false;
    }

    private boolean isEncrytionLengthValid(int enc_length) {
        if (enc_length == 4 || enc_length == 16) {
            return true;
        }
        return false;
    }

    private BluetoothCodecConfig buildCodecConfig(String config_id, int channel) {
        //BluetoothCodecConfig cc;
        int index = broadcast_supported_config.indexOf(config_id);
        int sr;
        long codecspecific1, codecspecific2;
        String isMono = SystemProperties.get("persist.vendor.btstack.enable.bap_ba_mono");
        Log.d(TAG,"buildCodecConfig:" + config_id + " index: " + index);
        switch(index) {
            case 0: //16_2
                sr = BluetoothCodecConfig.SAMPLE_RATE_16000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1001;//32kbps
                codecspecific2 = 1;
                break;
            case 1: //24_2
                sr = BluetoothCodecConfig.SAMPLE_RATE_24000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1002;//48kbps
                codecspecific2 = 1;
                break;
            case 2: //48_1
                sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1004;//80kbps
                codecspecific2 = 0;
                break;
            case 3: //48_2
                sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1004;//80kbps
                codecspecific2 = 1;
                break;
            case 4: //48_3
                sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1006;//96kbps
                codecspecific2 = 0;
                break;
            case 5: //48_4
                sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1006;//96kbps
                codecspecific2 = 1;
                break;
            case 6: //48_5
                sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1007;//124kbps
                codecspecific2 = 0;
                break;
            case 7: //48_6
                sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1007;//124kbps
                codecspecific2 = 1;
                break;

            default:
                sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                //ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                codecspecific1 = 1007;//80kbps
                codecspecific2 = 1;
                break;
            }
        //if (isMono.isEmpty() || isMono.equals("mono")) {
        //    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_MONO;
        //}
        BluetoothCodecConfig cc = new BluetoothCodecConfig(BluetoothCodecConfig.SOURCE_CODEC_TYPE_LC3,
                                      BluetoothCodecConfig.CODEC_PRIORITY_DEFAULT,
                                      sr, BluetoothCodecConfig.BITS_PER_SAMPLE_24,
                                      channel, codecspecific1, codecspecific2, 0, 0);
        return cc;
    }
    private static synchronized void setBapBroadcastService(BapBroadcastService instance) {
        if (DBG) {
            Log.d(TAG, "setBapBroadcastService(): set to: " + instance);
        }
        sBapBroadcastService = instance;
    }

    private void cleanup_broadcast() {
        if (DBG) Log.d (TAG, "EnableBapBroadcast");
        synchronized (mBapBroadcastLock) {
            if (mIsAdvertising) {
                mBapBroadcastNativeInterface.disableBroadcast(mAdvertisingSet.getAdvertiserId());
                mBroadcastAdvertiser.stopBapBroadcastAdvertising();
                int prev_state = mBroadcastState;
                mBroadcastState = BluetoothBapBroadcast.STATE_DISABLED;
                broadcastState(mBroadcastState, prev_state);
            }
        }
    }
    public boolean EnableBapBroadcast(String packageName) {
        if (DBG) Log.d (TAG, "EnableBapBroadcast");
        enforceCallingOrSelfPermission(BLUETOOTH_ADMIN_PERM, "Need BLUETOOTH ADMIN permission");
        if (mBroadcastState != BluetoothBapBroadcast.STATE_DISABLED) {
            return false;
        }
        Message msg = mHandler.obtainMessage(MSG_ENABLE_BROADCAST);
        mHandler.sendMessage(msg);
        return true;
    }
    public boolean DisableBapBroadcast(String packageName) {
        if (DBG) Log.d (TAG, "DisableBapBroadcast: state " + mBroadcastState);
        enforceCallingOrSelfPermission(BLUETOOTH_ADMIN_PERM, "Need BLUETOOTH ADMIN permission");
        if (mBroadcastState == BluetoothBapBroadcast.STATE_DISABLING ||
            mBroadcastState == BluetoothBapBroadcast.STATE_DISABLED) {
            return true;
        }
        Message msg = mHandler.obtainMessage(MSG_DISABLE_BROADCAST);
        mHandler.sendMessage(msg);
        return true;
    }
    public boolean SetEncryption(boolean enable, int enc_len,
                           boolean use_existing, String packageName) {
        if (DBG) Log.d (TAG,"SetEncryption");
        enforceCallingOrSelfPermission(BLUETOOTH_ADMIN_PERM, "Need BLUETOOTH ADMIN permission");
        mEncryptionEnabled = enable;
        if (enable) {
            if (!isEncrytionLengthValid(enc_len)) {
                if (DBG) Log.d (TAG,"SetEncryption: invalid encrytion length requested");
                return false;
            }
        } else {
            Log.d(TAG,"Selected unencrypted");
            enc_len = 0;
        }
        if (!use_existing) {
            Log.d (TAG,"Generate new ecrytpion key of lenght = " + enc_len);
            mEncryptionLength = enc_len;
            if (mBroadcastState == BluetoothBapBroadcast.STATE_ENABLED ||
                mBroadcastState == BluetoothBapBroadcast.STATE_STREAMING) {
                mEncKeyRefreshed = true;
                Message msg = mHandler.obtainMessage(MSG_RESET_ENCRYPTION_FLAG_TIMEOUT);
                mHandler.sendMessageDelayed(msg, 1000);
            }
            Message msg = mHandler.obtainMessage(MSG_SET_ENCRYPTION_KEY);
            mHandler.sendMessage(msg);
        }
        return true;
    }
    public byte[] GetEncryptionKey(String packageName) {
        if (DBG) Log.d (TAG,"GetBroadcastEncryptionKey: package name = " + packageName);
        enforceCallingOrSelfPermission(BLUETOOTH_ADMIN_PERM, "Need BLUETOOTH ADMIN permission");
        return BigBroadcastCode;
    }
    public int GetBapBroadcastStatus(String packageName) {
        if (DBG) Log.d (TAG,"GetBapBroadcastStatus: state = " + mBroadcastState + " package name = " + packageName);
        return mBroadcastState;
    }
    public boolean isBapBroadcastActive() {
        if (DBG) Log.d (TAG,"isBapBroadcastActive");
        if (mBapBADeviceIsActive == false) {
            Log.d (TAG,"isBapBroadcastActive: Broadcast is transitioning to off");
            return false;
        }
        return ((mBroadcastState == BluetoothBapBroadcast.STATE_ENABLED) ||
                (mBroadcastState == BluetoothBapBroadcast.STATE_STREAMING));
    }
    public BluetoothDevice getBapBroadcastDevice() {
        if (DBG) Log.d (TAG,"getBapBroadcastDevice");
        return mBapBADevice;
    }
    public String getBapBroadcastAddress() {
        if (DBG) Log.d (TAG,"getBapBroadcastAddress");
        return mBapBAAddress;
    }
    public boolean isBroadcastStreamingEncrypted() {
        return mEncryptionEnabled;
    }
    public boolean isBapBroadcastStreaming() {
        return (mBroadcastState == BluetoothBapBroadcast.STATE_STREAMING);
    }

    public String BapBroadcastGetAdvAddress() {
        if (DBG) Log.d (TAG,"BapBroadcastGetAdvAddress: " + mAdvAddress);
        return mAdvAddress;
    }

    public int BapBroadcastGetAdvAddrType() {
        return mAdvAddressType;
    }

    public int BapBroadcatGetAdvHandle() {
        //check if advertising
        return mAdvertisingSet.getAdvertiserId();
    }

    public List<BapBisInfo> BapBroadcastGetBisInfo() {
        if (isBapBroadcastStreaming()) {
            return mBapBisInfo;
        }
        Log.d(TAG,"BapBroadcastGetBisInfo: Broadcast is not active");
        return mBapBisInfo;
    }

    public byte[] BapBroadcastGetMetadata() {
        if (isBapBroadcastStreaming()) {
            return mBapBase.getMetadataContext();
        }
        Log.d(TAG,"BapBroadcastGetMetadata: Broadcast is not active");
        return mBapBase.getMetadataContext();
    }
    public void setCodecPreference(String config_id, int ch_mode) {
        if (isCodecConfigValid(config_id)) {
            setCodecPreference(buildCodecConfig(config_id, ch_mode));
        }
    }
    public void setCodecPreference(BluetoothCodecConfig newConfig) {
        if (DBG) Log.d (TAG, "setCodecPreference");
        if (newConfig.getCodecType() != BluetoothCodecConfig.SOURCE_CODEC_TYPE_LC3) {
            Log.e(TAG, "setCodecPreference: Invalid codec for broadcast mode: " + newConfig.getCodecType());
            return;
        }
        //mBapCodecConfig.updateBapCodecConfig(newConfig);
        if (mBroadcastState != BluetoothBapBroadcast.STATE_DISABLED)
            mBapBroadcastNativeInterface.setCodecConfigPreference(mAdvertisingSet.getAdvertiserId(),newConfig);
    }
    public void GetEncryptionKeyFromNative() {
        Log.e(TAG,"GetEncryptionKeyFromNative");
        Message msg = mHandler.obtainMessage(MSG_GET_ENCRYPTION_KEY);
        mHandler.sendMessage(msg);
    }
    private void setup_isodatapath(int adv_id, int big_handle,int num_bises, int[] bises) {
    }
    /* LE HAP broadcast hooks */
    public boolean startHAPBroadcast() {
        if (isBapBroadcastActive()) {
        //TODO: update codec config with HAP HQ mode
        //Terminate BIG if created
        //Notify codec config change to stack
        //Create BIG and update BASE
        } else {
        //TODO: update codec config with HAP HQ mode
        //Start Adv
        //Existing encryption key will be used for HAP as only music streaming is supported
        //Announcement content type will not be covered
        }
        return true;
    }
    public boolean stopHAPBroadcast() {
        //TODO: DisableAudioPath
        //Terminate BIG
        //update state to disabling
        //stop Adv
        //reset codec config to default config
        return true;
    }
    public void removeActiveDevice() {
        if (DBG) Log.d (TAG,"removeActiveDevice");
        //int [] bis_handles = {-1, -1};
        if (mBapBADeviceIsActive == false) {
            Log.d (TAG,"removeActiveDevice: mBapBADeviceIsActive is false, already removed");
            return;
        }
        mBapBADeviceIsActive = false;
        synchronized (mBapBroadcastLock) {
            if (mIsAdvertising &&
               (mBroadcastState == BluetoothBapBroadcast.STATE_ENABLED ||
                mBroadcastState == BluetoothBapBroadcast.STATE_STREAMING)) {
                mBapBroadcastNativeInterface.disableBroadcast(mAdvertisingSet.getAdvertiserId());
                //mBroadcastAdvertiser.stopBapBroadcastAdvertising();
            }
            if (!mBapBroadcastNativeInterface.setActiveDevice(false, mAdvertisingSet.getAdvertiserId())) {
                Log.d(TAG,"SetActiveNative failed");
            }
        }
        //notifyBroadcastEnabled(false);
    }

    public BluetoothCodecStatus getCodecStatus() {
        if (DBG) Log.d (TAG,"getCodecStatus");
        BluetoothCodecConfig[] mBapBACodecConfig = {mCodecConfig};
        return (new BluetoothCodecStatus(mCodecConfig, mBapBACodecConfig, mBapBACodecConfig));
    }
    public int setActiveDevice(BluetoothDevice device) {
        if (DBG) Log.d (TAG,"setActiveDevice");
        if (device == null) {
            removeActiveDevice();
            return ActiveDeviceManagerService.SHO_SUCCESS;
        }
        if (!Objects.equals(device, mBapBADevice)) {
            Log.d(TAG,"setActiveDevice: Not a Broadcast device");
            return ActiveDeviceManagerService.SHO_FAILED;
        }
        if (!mBapBroadcastNativeInterface.setActiveDevice(true, mAdvertisingSet.getAdvertiserId())) {
            Log.d(TAG,"SetActiveNative failed");
            return ActiveDeviceManagerService.SHO_FAILED;
        }
        mBapBADeviceIsActive = true;

        return ActiveDeviceManagerService.SHO_SUCCESS;
    }

    public void notifyBroadcastEnabled(boolean enabled) {
        if (DBG) Log.d (TAG,"notifyBroadcastEnabled: " + enabled);
        ActiveDeviceManagerService activeDeviceManager = ActiveDeviceManagerService.get();
        if (enabled)
            activeDeviceManager.enableBroadcast(mBapBADevice);
        else
            activeDeviceManager.disableBroadcast();
    }

    public void updateMetadataFromAvrcp(MediaMetadata data) {
        if (DBG) Log.d (TAG,"updateMetadataFromAvrcp");
        mTrackMetadata = new TrackMetadata(data);
    }
    public void messageFromNative(BapBroadcastStackEvent event) {
        if (DBG) Log.d (TAG,"messageFromNative: event " + event);
        switch(event.type) {
            case BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_STATE_CHANGED:
                {
                    Message msg =
                        mHandler.obtainMessage(MSG_FROM_NATIVE_BROADCAST_STATE,
                                               event.valueInt, event.advHandle);
                    mHandler.sendMessage(msg);
                }
                break;
            case BapBroadcastStackEvent.EVENT_TYPE_BROADCAST_AUDIO_STATE_CHANGED:
                {
                    Message msg =
                        mHandler.obtainMessage(MSG_FROM_NATIVE_BROADCAST_AUDIO_STATE,
                                               event.valueInt, event.advHandle);
                    mHandler.sendMessage(msg);
                }
                break;
            case BapBroadcastStackEvent.EVENT_TYPE_CODEC_CONFIG_CHANGED:
                {
                    Message msg =
                        mHandler.obtainMessage(MSG_FROM_NATIVE_CODEC_STATE);
                    msg.obj = event.codecStatus;
                    mHandler.sendMessage(msg);
                }
                break;
            case BapBroadcastStackEvent.EVENT_TYPE_ENC_KEY_GENERATED:
                {
                    Message msg =
                        mHandler.obtainMessage(MSG_FROM_NATIVE_ENCRYPTION_KEY);
                    msg.obj = event.key;
                    mHandler.sendMessage(msg);
                }
                break;
            case BapBroadcastStackEvent.EVENT_TYPE_SETUP_BIG:
                {
                    mBIGHandle =  event.bigHandle;
                    mNumBises = event.NumBises;
                    Message msg =
                        mHandler.obtainMessage(MSG_FROM_NATIVE_SETUP_BIG,event.valueInt, event.advHandle);
                    mHandler.sendMessage(msg);
                }
                break;
            default:
              Log.e (TAG,"messageFromNative: Invalid");
        }
    }
    class TrackMetadata {
     private String title;
     private String artistName;
     private String albumName;
     private String genre;
     private long playingTimeMs;

         public TrackMetadata(MediaMetadata data) {
             if (data == null) return;
             artistName = stringOrBlank(data.getString(MediaMetadata.METADATA_KEY_ARTIST));
             albumName = stringOrBlank(data.getString(MediaMetadata.METADATA_KEY_ALBUM));
             title = data.getString(MediaMetadata.METADATA_KEY_TITLE);
             genre = stringOrBlank(data.getString(MediaMetadata.METADATA_KEY_GENRE));
             playingTimeMs = data.getLong(MediaMetadata.METADATA_KEY_DURATION);
         }
         private String stringOrBlank(String s) {
            return s == null ? new String() : s;
         }
    }
    class BroadcastAdvertiser {
      public BroadcastAdvertiser() {
          Log.i(TAG,"BroadcastAdvertiser");
          mCallback = new BapBroadcastAdvertiserCallback();
          mAdvertiser = mBluetoothAdapter.getBluetoothLeAdvertiser();
          if (mAdvertiser == null) {
              Log.e(TAG, "BroadcastAdvertiser: mAdvertiser is null");
          }
      }
      public void startBapBroadcastAdvertising() {
          Log.i(TAG,"startBapBroadcastAdvertising");
          AdvertisingSetParameters.Builder adv_param =
                         new AdvertisingSetParameters.Builder();
          adv_param.setLegacyMode(false);
          adv_param.setConnectable(false);
          adv_param.setScannable(false);
          adv_param.setInterval(AdvertisingSetParameters.INTERVAL_MIN); //100msec
          adv_param.setTxPowerLevel(AdvertisingSetParameters.TX_POWER_HIGH);
          AdvertiseData AdvData = new AdvertiseData.Builder()
                                      .setIncludeDeviceName(true)
                                      .addServiceData(new ParcelUuid(BROADCAST_AUDIO_UUID), new byte[0]).build();
          PeriodicAdvertisingParameters.Builder periodic_param = new PeriodicAdvertisingParameters.Builder();
          periodic_param.setIncludeTxPower(true);
          periodic_param.setInterval(320);
          AdvertiseData PeriodicData = new AdvertiseData.Builder().addServiceData(new ParcelUuid(BASIC_AUDIO_UUID), new byte[0]).build();
          Log.i(TAG,"Calling startAdvertisingSet");
          mAdvertiser.startAdvertisingSet(adv_param.build(), AdvData, null, periodic_param.build(), PeriodicData, 0, 0, mCallback);
      }
      public void stopBapBroadcastAdvertising() {
          Log.i(TAG,"stopBapBroadcastAdvertising");
          if (mAdvertiser != null)
              mAdvertiser.stopAdvertisingSet(mCallback);
      }

      public void updatePAwithBase() {
          Log.i(TAG,"updatePAwithBase");
          AdvertiseData PeriodicData = new AdvertiseData.Builder().addServiceData(new ParcelUuid(BASIC_AUDIO_UUID), mBapBase.getBapBaseInfo()).build();
          mAdvertisingSet.setPeriodicAdvertisingData(PeriodicData);
      }
    }

    private class BapBroadcastAdvertiserCallback extends AdvertisingSetCallback {
        @Override
        public void onAdvertisingSetStarted(AdvertisingSet advertisingSet, int txPower,
                                         int status) {
            Log.i(TAG, "onAdvertisingSetStarted status " + status
                 + " advertisingSet: " + advertisingSet + " txPower " + txPower);
            if (status != BluetoothGatt.GATT_SUCCESS) {
                Log.e(TAG,"Failed to start Broadcast Advertisement");
                int prev_state = mBroadcastState;
                mBroadcastState = BluetoothBapBroadcast.STATE_DISABLED;
                broadcastState(mBroadcastState,prev_state);
            }
            if (status == BluetoothGatt.GATT_SUCCESS) {
                mAdvertisingSet = advertisingSet;
                mIsAdvertising = true;
                int prev_state = mBroadcastState;
                mBroadcastState = BluetoothBapBroadcast.STATE_ENABLED;
                Log.i(TAG,"onAdvertisingSetStarted: adv_id = " + advertisingSet.getAdvertiserId() + "copied id = " + mAdvertisingSet.getAdvertiserId());
                broadcastState(mBroadcastState,prev_state);
                if (mHandler.hasMessages(MSG_RESET_ENCRYPTION_FLAG_TIMEOUT)) {
                    Message msg =
                        mHandler.obtainMessage(MSG_SET_BROADCAST_ACTIVE);
                    mHandler.sendMessageDelayed(msg,600);
                } else {
                    notifyBroadcastEnabled(true);
                }
                int mChMode = mCodecConfig.getChannelMode();
                switch (mChMode) {
                    case BluetoothCodecConfig.CHANNEL_MODE_MONO:
                    case BluetoothCodecConfig.CHANNEL_MODE_JOINT_STEREO:
                        mNumBises = 1 * mNumSubGrps;
                        break;
                    case BluetoothCodecConfig.CHANNEL_MODE_STEREO:
                        mNumBises = 2 * mNumSubGrps;
                        break;
                    default:
                        Log.e(TAG,"channel mode unknown");
                }
                mBapBase.populateBase();
                mBroadcastAdvertiser.updatePAwithBase();
                mAdvertisingSet.getOwnAddress();
            }
        }

        @Override
        public void onAdvertisingSetStopped(AdvertisingSet advertisingSet) {
            Log.i(TAG, "onAdvertisingSetStopped advertisingSet: " + advertisingSet);
            mIsAdvertising = false;
            int prev_state = mBroadcastState;
            if (goingDown) {
                Message msg = mHandler.obtainMessage(MSG_UPDATE_BROADCAST_STATE,
                               BluetoothBapBroadcast.STATE_DISABLING);
                mHandler.sendMessageDelayed(msg,500);
                goingDown = false;
            } else {
                mBroadcastState = BluetoothBapBroadcast.STATE_DISABLED;
                broadcastState(mBroadcastState, prev_state);
            }
        }

        @Override
        public void onAdvertisingEnabled(AdvertisingSet advertisingSet, boolean enable,
                                         int status) {
            Log.i(TAG, "onAdvertisingEnabled advertisingSet: " + advertisingSet
                    + " status " + status + " enable: " + enable);
        }

        @Override
        public void onAdvertisingDataSet(AdvertisingSet advertisingSet, int status) {
            Log.i(TAG, "onAdvertisingDataSet advertisingSet: " + advertisingSet
                    + " status " + status);
            if (status == BluetoothGatt.GATT_SUCCESS) {
                Log.i(TAG, "onAdvertisingDataSet: Base Info updated");
            }
        }
        @Override
        public void onAdvertisingParametersUpdated(AdvertisingSet advertisingSet,
                                                   int txPower, int status) {
            Log.i(TAG, "onAdvertisingParametersUpdated  advertisingSet: " + advertisingSet
                    + " status " + status  + " txPower " + txPower);
        }

        @Override
        public void onOwnAddressRead(AdvertisingSet advertisingSet, int addressType,
                                     String address) {
            Log.i(TAG, "onOwnAddressRead advertisingSet: " + advertisingSet
                    + " address " + address + " addressType " + addressType);
            mAdvAddress = address;
            mAdvAddressType = addressType;
        }

    }
    class BapBase {
        private final int LC3_SAMPLE_RATE_8000 = 0x01;
        private final int LC3_SAMPLE_RATE_16000 = 0x02;
        private final int LC3_SAMPLE_RATE_24000 = 0x03;
        private final int LC3_SAMPLE_RATE_32000 = 0x04;
        private final int LC3_SAMPLE_RATE_44100 = 0x05;
        private final int LC3_SAMPLE_RATE_48000 = 0x06;

        int presentationDelay = 0x004E20;
        byte [] mPresentationDelay = new byte[3];
        byte [] mCodecId = new byte[5];
        byte [] mCodecSpecificLength = new byte[1];
        byte [] mCodecSpecificSampleRate = new byte[3];
        byte [] mCodecSpecificFrameDuration = new byte[3];
        byte [] mCodecSpecificAudioLocation = new byte[6];
        byte [] mCodecSpecificOctetsPerFrame = new byte[3];
        byte [] mCodecSpecificLengthL2 = new byte[1];
        byte [] mCodecSpecificSampleRateL2 = new byte[3];
        byte [] mCodecSpecificFrameDurationL2 = new byte[3];
        byte [] mCodecSpecificAudioLocationL2 = new byte[6];
        byte [] mCodecSpecificOctetsPerFrameL2 = new byte[3];
        byte [] mMetadataLength = new byte[1];
        byte [] mMetadataContext = new byte[3];
        byte [] mNumSubgroups = new byte[1];
        byte [] mL2CodecID = new byte[1];
        byte [] mL2CodecSpecificLength = new byte[1];
        byte [] mL2mMetadataLength = new byte[1];
        byte [] mL2NumBises = new byte[1];
        byte [] mL2BisIndices = new byte[2];
        byte [] mL3BisIndex = new byte[1];
        byte [] mL3CodecSpecificLength = new byte[1];
        byte [] mL3CodecSpecificAudioLocation = new byte[6];
        byte mSampleRateLength = 2;
        byte mSampleRateType = 0x01;
        byte mFrameDurationLength = 2;
        byte mFrameDurationType = 0x02;
        byte mFrameDuration_7_5 = 0x00;//7.5 msec
        byte mFrameDuration_10 = 0x01;//10msec
        byte mAudioLocationLength = 5;
        byte mAudioLocationType = 0x03;
        byte mAudioLocationLeft = 0x01;
        byte mAudioLocationRight = 0x02;
        byte mAudioLocationCentre = 0x04;
        byte mOctetsPerFrameLength = 3;
        byte mOctestPerFrameType = 0x04;
        long LC3_CODEC_ID_OLD = 0x0000000001;
        long LC3_CODEC_ID = 0x0000000007;
        byte mCodecConfigLength = 0x10; //to be changed
        byte mMediaContextType = 0x10;
        byte [] BapBaseArray = null;
        //Metadata AD type
        //Metadata
      public BapBase() {
          //mccid = 0;
          //int presentationDelay = 0x000014;
          mPresentationDelay = intTobyteArray(presentationDelay, 3);
          if (new_codec_id) {
              mCodecId = longTobyteArray(LC3_CODEC_ID,5);
          } else {
              mCodecId = longTobyteArray(LC3_CODEC_ID_OLD,5);
          }
          mCodecSpecificLength[0] = mCodecConfigLength;
          mCodecSpecificSampleRate = updateSampleRate();
          mCodecSpecificFrameDuration = updateFrameDuration();
          mCodecSpecificAudioLocation = updateAudioLocation(0);
          mCodecSpecificOctetsPerFrame = updateOctetsPerFrame();
          mMetadataLength[0] = (byte)0x03;
          int index = 0;
          mMetadataContext[index++] = (byte)0x02; //length
          mMetadataContext[index++] = (byte)mMediaContextType; //Type
          mMetadataContext[index++] = (byte)0x01; //Value Music
          mNumSubgroups[0] = (byte)mNumSubGrps; // only one set of broadcast is supported.
      }
      public byte [] getBapBaseInfo() {
          return BapBaseArray;
      }
      public void updateBIGhandle(int handle) {
          mBIGHandle = handle;
      }

      public byte[] getMetadataContext() {
          return mMetadataContext;
      }
      public byte [] updateSampleRate() {
          int SR = mCodecConfig.getSampleRate();
          byte bytevalue;
          switch (SR) {
              case BluetoothCodecConfig.SAMPLE_RATE_48000:
                bytevalue = (byte)0x06;
                break;
              case BluetoothCodecConfig.SAMPLE_RATE_44100:
                bytevalue = (byte)0x05;
                break;
              case BluetoothCodecConfig.SAMPLE_RATE_32000:
                bytevalue = (byte)0x04;
                break;
              case BluetoothCodecConfig.SAMPLE_RATE_24000:
                bytevalue = (byte)0x03;
                break;
              case BluetoothCodecConfig.SAMPLE_RATE_16000:
                bytevalue = (byte)0x02;
                break;
              case BluetoothCodecConfig.SAMPLE_RATE_8000:
                bytevalue = (byte)0x01;
                break;
              default:
                bytevalue = (byte)0x06;
          }
          byte [] ltv = {mSampleRateLength, mSampleRateType, bytevalue};
          return ltv;
      }
      public byte[] updateOctetsPerFrame() {
          long bitrate = (int) mCodecConfig.getCodecSpecific1();
          byte bytevalue;
          switch ((int)bitrate) {
              case 1001:
                bytevalue = (byte)40;
                break;
              case 1002:
                bytevalue = (byte)60;
                break;
              case 1005:
                bytevalue = (byte)100;
                break;
              case 1006:
                bytevalue = (byte)120;
                break;
              case 1007:
                bytevalue = (byte)155;
                break;
              default:
                bytevalue = (byte)100;
          }
          Log.d(TAG,"updateOctetsPerFrame: " + bytevalue);
          byte [] ltv = {mOctetsPerFrameLength, mOctestPerFrameType, bytevalue, 0x00};
          return ltv;
      }
      public byte [] updateHAPSampleRate() {
          int SR = mCodecConfig.getSampleRate();
          byte bytevalue;
          switch (SR) {
              case BluetoothCodecConfig.SAMPLE_RATE_16000:
                bytevalue = (byte)0x02;
                break;
              case BluetoothCodecConfig.SAMPLE_RATE_24000:
                bytevalue = (byte)0x03;
              default:
                bytevalue = (byte)0x02;
          }
          byte[] ltv = {mSampleRateLength, mSampleRateType, bytevalue};
          return ltv;
      }
      public byte [] updateHapOctetsPerFrame() {
          long bitrate = mCodecConfig.getCodecSpecific1();
          byte bytevalue;
          switch((int)bitrate) {
              case 1000:
                bytevalue = (byte)40;
                break;
              case 1001:
                bytevalue = (byte)60;
                break;
              default:
                bytevalue = (byte)40;
          }
          byte [] ltv = {mOctetsPerFrameLength, mOctestPerFrameType, bytevalue};
          return ltv;
      }
      public byte [] updateAudioLocation(int bis_index) {
          int ch_mode = mCodecConfig.getChannelMode();
          byte ch = 0;
          if (bis_index == 0) {
              // stereo
              if (ch_mode == BluetoothCodecConfig.CHANNEL_MODE_STEREO ||
                  ch_mode == BluetoothCodecConfig.CHANNEL_MODE_JOINT_STEREO)
                  ch = (byte)0x03;
              else if (ch_mode == BluetoothCodecConfig.CHANNEL_MODE_MONO)
                  ch = (byte)0x00;
          } else {
              if (ch_mode == BluetoothCodecConfig.CHANNEL_MODE_STEREO) {
                  int bises = (mNumBises/((int)mNumSubgroups[0]));
                  ch = (byte)(mAudioLocationRight - (bis_index % bises));
              } else if (ch_mode == BluetoothCodecConfig.CHANNEL_MODE_JOINT_STEREO) {
                  ch = (byte)0x03;
              } else if (ch_mode == BluetoothCodecConfig.CHANNEL_MODE_MONO) {
                  ch = (byte)0x00;
              }
          }
          byte [] loc = {mAudioLocationLength, mAudioLocationType, ch, 0x00, 0x00, 0x00};
          return loc;
      }
      public byte[] updateFrameDuration() {
          byte[] ltv = {mFrameDurationLength,mFrameDurationType,mFrameDuration_10};
          return ltv;
      }
      public byte[] intTobyteArray(int intValue, int bytelen) {
          byte [] val = new byte[bytelen];
          for (int i = 0; i < bytelen; i++) {
              val[(bytelen - 1) -i] = (byte)((intValue >> (8 *(bytelen - (i + 1)))) & 0x000000FF);
          }
          return val;
      }
      public byte [] longTobyteArray(long longValue, int bytelen) {
          byte [] val = new byte[bytelen];
          for (int i = 0; i < bytelen; i++) {
              val[(bytelen - 1) -i] = (byte)((longValue >> (8 *(bytelen - (i + 1)))) & 0x00000000000000FF);
          }
          return val;
      }
      public int calculateBisPerGroup() {
          int mChMode = mCodecConfig.getChannelMode();
          int numbis = 2;
          switch (mChMode) {
              case BluetoothCodecConfig.CHANNEL_MODE_MONO:
              case BluetoothCodecConfig.CHANNEL_MODE_JOINT_STEREO:
                  Log.d(TAG,"BisPerGroup is 1");
                  numbis = 1;
                  break;
              case BluetoothCodecConfig.CHANNEL_MODE_STEREO:
                  Log.d(TAG,"BisPerGroup is 2");
                  numbis = 2;
                  break;
              default:
                  Log.e(TAG,"channel mode unknown");
          }
          return numbis;
      }
      public void populateBase() {
          if (DBG) Log.d(TAG,"populateBase");
          byte [] baseL1 = populate_level1_base();
          byte [] baseL2 = populate_level2_base();
          byte [] baseL3 = populate_level3_base();
          ByteArrayOutputStream ByteStr = new ByteArrayOutputStream();
          ByteStr.write(baseL1, 0, baseL1.length);
          ByteStr.write(baseL2, 0, baseL2.length);
          ByteStr.write(baseL3, 0, baseL3.length);
          BapBaseArray = ByteStr.toByteArray();
      }
      private byte [] populate_level1_base() {
          mPresentationDelay = intTobyteArray(presentationDelay, 3);
          if (new_codec_id) {
              mCodecId = longTobyteArray(LC3_CODEC_ID,5);
          } else {
              mCodecId = longTobyteArray(LC3_CODEC_ID_OLD,5);
          }
          mCodecSpecificLength[0] = mCodecConfigLength;
          mCodecSpecificSampleRate = updateSampleRate();
          mCodecSpecificFrameDuration = updateFrameDuration();
          mCodecSpecificAudioLocation = updateAudioLocation(0);
          mCodecSpecificOctetsPerFrame = updateOctetsPerFrame();
          mMetadataLength[0] = (byte)0x03;
          byte [] mediacontext = {2, mMediaContextType, (byte)0x01};
          mNumSubgroups[0] = (byte)mNumSubGrps;//calculate based on num bises and channel mode

          ByteArrayOutputStream ByteStr = new ByteArrayOutputStream();
          ByteStr.write(mPresentationDelay, 0, mPresentationDelay.length);
          ByteStr.write(mCodecId, 0, mCodecId.length);
          ByteStr.write(mCodecSpecificLength, 0, mCodecSpecificLength.length);
          ByteStr.write(mCodecSpecificSampleRate, 0, mCodecSpecificSampleRate.length);
          ByteStr.write(mCodecSpecificFrameDuration, 0, mCodecSpecificFrameDuration.length);
          ByteStr.write(mCodecSpecificAudioLocation, 0, mCodecSpecificAudioLocation.length);
          ByteStr.write(mCodecSpecificOctetsPerFrame, 0, mCodecSpecificOctetsPerFrame.length);
          ByteStr.write(mMetadataLength, 0, mMetadataLength.length);
          ByteStr.write(mMetadataContext, 0, mMetadataContext.length);
          ByteStr.write(mNumSubgroups, 0, mNumSubgroups.length);
          return ByteStr.toByteArray();
      }
      private byte [] populate_level2_base() {
          Log.d(TAG,"populate_level2_base, subgroup = " + mNumSubgroups[0]);
          ByteArrayOutputStream ByteStr = new ByteArrayOutputStream();
          //byte [] mL2CodecSpecificLength = new byte[1];
          byte [] metalength = new byte[1];
          int bisPerGroup = calculateBisPerGroup();//mNumBises/mNumSubGrps;
          byte [] numBises = new byte[1];
          numBises = intTobyteArray(bisPerGroup,1);
          byte [] bisInd = new byte[bisPerGroup];
          for (int i = 0; i < mNumSubgroups[0]; i++) {
              if (mPartialSimulcast) {
                  if (i < (mNumSubgroups[0] / 2)) {
                      //High quality
                      byte[] mcid = new byte[1];
                      mcid = intTobyteArray(0xFE,1);
                      mL2CodecSpecificLength = intTobyteArray(0,1);//(byte) 0;
                      ByteStr.write(mcid, 0, mcid.length);
                      ByteStr.write(mL2CodecSpecificLength, 0, mL2CodecSpecificLength.length);
                  } else {
                      //Low quality
                      byte[] mcid = new byte[5];
                      if (new_codec_id) {
                          mcid = longTobyteArray(LC3_CODEC_ID,5);
                      } else {
                          mcid = longTobyteArray(LC3_CODEC_ID_OLD,5);
                      }
                      mCodecSpecificLengthL2 = intTobyteArray(mCodecConfigLength, 1);
                      mCodecSpecificSampleRateL2 = updateHAPSampleRate();
                      mCodecSpecificFrameDurationL2 = updateFrameDuration();
                      mCodecSpecificAudioLocationL2 = updateAudioLocation(0);
                      mCodecSpecificOctetsPerFrameL2 = updateHapOctetsPerFrame();
                      ByteStr.write(mcid, 0, mcid.length);
                      ByteStr.write(mL2CodecSpecificLength, 0, mL2CodecSpecificLength.length);
                      ByteStr.write(mCodecSpecificSampleRateL2, 0, mCodecSpecificSampleRateL2.length);
                      ByteStr.write(mCodecSpecificFrameDurationL2, 0, mCodecSpecificFrameDurationL2.length);
                      ByteStr.write(mCodecSpecificAudioLocationL2, 0, mCodecSpecificAudioLocationL2.length);
                      ByteStr.write(mCodecSpecificOctetsPerFrameL2, 0, mCodecSpecificOctetsPerFrameL2.length);
                  }
                  metalength = intTobyteArray(0, 1);//(byte)0;
                  for (int j = 0; j < bisPerGroup;j++) {
                      bisInd[j] = (byte)(1 + (bisPerGroup * i) + j);
                  }
                  ByteStr.write(metalength, 0, metalength.length);
                  ByteStr.write(numBises, 0, numBises.length);
                  ByteStr.write(bisInd, 0, bisInd.length);
              } else {
                  byte [] mcid = new byte[1];
                  mcid = intTobyteArray(0xFE,1);//(byte)0xFE;
                  mL2CodecSpecificLength = intTobyteArray(0,1);//(byte)0;
                  metalength = intTobyteArray(0,1);//(byte)0;
                  for (int j = 0; j < bisPerGroup;j++) {
                      bisInd[j] = (byte)(1 + (bisPerGroup * i) + j);
                  }
                  ByteStr.write(mcid, 0, mcid.length);
                  ByteStr.write(mL2CodecSpecificLength, 0, mL2CodecSpecificLength.length);
                  ByteStr.write(metalength, 0, metalength.length);
                  ByteStr.write(numBises, 0, numBises.length);
                  ByteStr.write(bisInd, 0, bisInd.length);
              }
          }
          return ByteStr.toByteArray();
      }
      private byte[] populate_level3_base() {
          ByteArrayOutputStream ByteStr = new ByteArrayOutputStream();
          for (int i = 0; i < mNumBises; i++) {
              byte[] index = new byte[1];
              byte [] configlength = new byte[1];
              index[0] = (byte)(1 + i); //fetch from mAdvertisingSet
              configlength[0] = (byte)6;
              byte [] config = updateAudioLocation(i+1);
              ByteStr.write(index, 0, index.length);
              ByteStr.write(configlength,0, configlength.length);
              ByteStr.write(config, 0, config.length);
              mBapBisInfo.add(new BapBisInfo((int)index[0], mCodecId, mCodecSpecificSampleRate, mCodecSpecificFrameDuration,
                              config, mCodecSpecificOctetsPerFrame, mMetadataContext));
          }
          return ByteStr.toByteArray();
      }
    }
    public class BapBisInfo {
        public int BisIndex;
        public byte [] mCodecId = new byte[5];
        public CodecConfigLtv BisCodecConfig;
        public MetadataLtv BisMetadata;
        public BapBisInfo(int index, byte[] codecId, byte[] CodecSpecificSampleRate, byte[] CodecSpecificFrameDuration,
                              byte[] CodecSpecificAudioLocation, byte[] CodecSpecificOctetsPerFrame, byte[] AudioContext) {
            BisIndex = index;
            mCodecId = codecId;
            BisCodecConfig = new CodecConfigLtv(CodecSpecificSampleRate, CodecSpecificFrameDuration,
                                            CodecSpecificAudioLocation, CodecSpecificOctetsPerFrame);
            BisMetadata = new MetadataLtv(AudioContext);
        }
    }
    public class CodecConfigLtv{
        byte [] mCodecSpecificSampleRate;
        byte [] mCodecSpecificFrameDuration;
        byte [] mCodecSpecificAudioLocation;
        byte [] mCodecSpecificOctetsPerFrame;
        public CodecConfigLtv(byte[] CodecSpecificSampleRate,
                              byte[] CodecSpecificFrameDuration,
                              byte[] CodecSpecificAudioLocation,
                              byte[] CodecSpecificOctetsPerFrame) {
            mCodecSpecificSampleRate = CodecSpecificSampleRate;
            mCodecSpecificFrameDuration = CodecSpecificFrameDuration;
            mCodecSpecificAudioLocation = CodecSpecificAudioLocation;
            mCodecSpecificOctetsPerFrame = CodecSpecificOctetsPerFrame;
        }

        public byte[] getByteArray() {
            ByteArrayOutputStream outputStream = new ByteArrayOutputStream();
            try {
                outputStream.write(mCodecSpecificSampleRate);
                outputStream.write(mCodecSpecificFrameDuration);
                outputStream.write(mCodecSpecificAudioLocation);
                outputStream.write(mCodecSpecificOctetsPerFrame);
            } catch (IOException e) {
                Log.e(TAG, "getBytes: ioexception caught!" + e);
                return null;
            }
            return outputStream.toByteArray( );
        }
    }
    public class MetadataLtv {
        byte[] mAudioContext;
        public MetadataLtv(byte[] audiocontext) {
            mAudioContext = audiocontext;
        }
        public byte[] getByteArray() {
            return mAudioContext;
        }
    }
    class BapCodecConfig {
        public BapCodecConfig() {
        //Default configuration
            int sr, ch_mode;
            long codecspecific1;
            switch(mBapConfigSettings) {
                case 1:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_16000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_MONO;
                    codecspecific1 = 1001;//32kbps
                    break;
                case 2:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_16000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                    codecspecific1 = 1001;//32kbps
                    break;
                case 3:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_MONO;
                    codecspecific1 = 1004;//80kbps
                    break;
                case 4:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                    codecspecific1 = 1004;//80kbps
                    break;
                case 5:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_MONO;
                    codecspecific1 = 1006;//96kbps
                    break;
                case 6:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                    codecspecific1 = 1006;//96
                    break;
                case 7:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_MONO;
                    codecspecific1 = 1007;//124
                    break;
                case 8:
                default:
                    sr = BluetoothCodecConfig.SAMPLE_RATE_48000;
                    ch_mode = BluetoothCodecConfig.CHANNEL_MODE_STEREO;
                    codecspecific1 = 1007;
                    break;

            }
            mCodecConfig = new BluetoothCodecConfig(BluetoothCodecConfig.SOURCE_CODEC_TYPE_LC3,
                                                    BluetoothCodecConfig.CODEC_PRIORITY_DEFAULT,
                                                    sr, BluetoothCodecConfig.BITS_PER_SAMPLE_24,
                                                    ch_mode, codecspecific1, 1, 0, 0);
            if (mPartialSimulcast) {
                mHapCodecConfig = new BluetoothCodecConfig(BluetoothCodecConfig.SOURCE_CODEC_TYPE_LC3,
                                                        BluetoothCodecConfig.CODEC_PRIORITY_DEFAULT,
                                                        BluetoothCodecConfig.SAMPLE_RATE_16000,
                                                        BluetoothCodecConfig.BITS_PER_SAMPLE_24,
                                                        BluetoothCodecConfig.CHANNEL_MODE_STEREO,
                                                        1000, 1, 0, 0);

            }
        }
        public void updateBapCodecConfig(BluetoothCodecConfig newConfig) {
            if (DBG) Log.d(TAG, "updateBapCodecConfig: " + newConfig);
            mCodecConfig = newConfig;
        }
    }

    /**
     * Binder object: must be a static class or memory leak may occur.
     */
    @VisibleForTesting
    static class BluetoothBapBroadcastBinder extends IBluetoothBapBroadcast.Stub
            implements IProfileServiceBinder {
        private BapBroadcastService mService;

        private BapBroadcastService getService() {
            if (!Utils.checkCaller()) {
                Log.w(TAG, "A2DP call not allowed for non-active user");
                return null;
            }

            if (mService != null && mService.isAvailable()) {
                return mService;
            }
            return null;
        }

        BluetoothBapBroadcastBinder(BapBroadcastService svc) {
            mService = svc;
        }

        @Override
        public void cleanup() {
            mService = null;
        }
        @Override
        public boolean SetBapBroadcast(boolean enable, String packageName) {
            BapBroadcastService service = getService();
            if (service == null) {
                return false;
            }
            if (enable) {
                return service.EnableBapBroadcast(packageName);
            }
            else {
                return service.DisableBapBroadcast(packageName);
            }
            //return false;
        }

        @Override
        public boolean SetEncryption(boolean enable, int enc_len, boolean use_existing,
                         String packageName) {
            BapBroadcastService service = getService();
            if (service == null) {
                return false;
            }
            return service.SetEncryption(enable, enc_len, use_existing, packageName);
        }

        @Override
        public byte[] GetEncryptionKey(String packageName) {
            BapBroadcastService service = getService();
            if (service == null) {
                return null;
            }
            return service.GetEncryptionKey(packageName);
        }
        @Override
        public int GetBapBroadcastStatus(String packageName) {
            BapBroadcastService service = getService();
            if (service == null) {
                return BluetoothBapBroadcast.STATE_DISABLED;
            }
            return service.GetBapBroadcastStatus(packageName);
        }
    }
}
