/******************************************************************************
 *  Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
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

package com.android.bluetooth.mcp;

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothProfile;
import com.android.bluetooth.btservice.ProfileService;
import android.bluetooth.BluetoothUuid;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.SharedPreferences;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioManager;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.os.ParcelUuid;
import android.os.SystemProperties;
import android.os.UserManager;
import android.util.Log;
import android.os.Message;
import android.os.Binder;
import android.os.IBinder;

import com.android.bluetooth.BluetoothMetricsProto;
import com.android.bluetooth.Utils;
import com.android.bluetooth.btservice.AdapterService;
import com.android.bluetooth.btservice.MetricsLogger;
import com.android.bluetooth.btservice.ProfileService;
import com.android.bluetooth.btservice.ServiceFactory;
import com.android.internal.annotations.VisibleForTesting;

import java.util.Map;
import java.util.HashMap;
import java.util.List;
import java.util.Objects;
import java.util.concurrent.TimeUnit;

/**
 * Provides Bluetooth MCP profile as a service in the Bluetooth application.
 * @hide
 */
public class McpService extends ProfileService {

    private static final String TAG = "McpService";
    private static final boolean DBG = true;
    public static final int MUSIC_PLAYER_CONTROL = 28;
    private static McpService sMcpService;
    private BroadcastReceiver mBondStateChangedReceiver;

    private BluetoothDevice mActiveDevice;
    private AdapterService mAdapterService;
    private McpNativeInterface mNativeInterface;
    private static McpService sInstance = null;
    private Context mContext;
    private McsMessageHandler mHandler;
    private int mMaxConnectedAudioDevices = 1;

    public static final String ACTION_CONNECTION_STATE_CHANGED =
                "com.android.bluetooth.mcp.action.CONNECTION_STATE_CHANGED";
    //native event
    static final int EVENT_TYPE_CONNECTION_STATE_CHANGED = 1;
    static final int EVENT_TYPE_MEDIA_CONTROL_POINT_CHANGED = 2;
    static final int EVENT_TYPE_TRACK_POSITION_CHANGED = 3;
    static final int EVENT_TYPE_PLAYING_ORDER_CHANGED = 4;
  //MCP to JNI update
    static final int MEDIA_STATE_UPDATE = 5;
    static final int MEDIA_CONTROL_POINT_OPCODES_SUPPORTED_UPDATE =6;
    static final int MEDIA_PLAYER_NAME_UPDATE = 7;
    static final int TRACK_CHANGED_UPDATE = 8;
    static final int TRACK_TITLE_UPDATE = 9;
    static final int TRACK_POSITION_UPDATE = 10;
    static final int TRACK_DURATION_UPDATE = 11;
    static final int PLAYING_ORDER_SUPPORT_UPDATE = 12;
    static final int PLAYING_ORDER_UPDATE = 13;
    static final int CONTENT_CONTROL_ID_UPDATE = 14;
    static final int ACTIVE_DEVICE_CHANGE = 15;
    static final int BOND_STATE_CHANGE = 16;

    @Override
    protected IProfileServiceBinder initBinder() {
        return new McpBinder(this);
    }

    @Override
    protected void create() {
        Log.i(TAG, "create()");
    }

    @Override
    protected void cleanup() {
        Log.i(TAG, "cleanup()");
    }

    @Override
    protected boolean start() {
        Log.i(TAG, "start()");
        if (sMcpService != null) {
            Log.w(TAG, "McpService is already running");
            return true;
        }
        if (DBG) {
            Log.d(TAG, " Create McpService Instance");
        }

        mContext = this;
        mAdapterService = Objects.requireNonNull(AdapterService.getAdapterService(),
                "AdapterService cannot be null when McpService starts");
        mNativeInterface = Objects.requireNonNull(McpNativeInterface.getInstance(),
                "McpNativeInterface cannot be null when McpService starts");
        // Step 2: Get maximum number of connected audio devices
        mMaxConnectedAudioDevices = mAdapterService.getMaxConnectedAudioDevices();
        Log.i(TAG, "Max connected audio devices set to " + mMaxConnectedAudioDevices);
        //handle to synchronized tx and rx message
        if (mHandler != null) {
            mHandler = null;
        }
        HandlerThread thread = new HandlerThread("BluetoothMCSHandler");
        thread.start();
        Looper looper = thread.getLooper();
        mHandler = new McsMessageHandler(looper);
        mNativeInterface.init();
        Log.d(TAG, "mcp native init done");
        IntentFilter filter = new IntentFilter();

        filter.addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED);
        mBondStateChangedReceiver = new BondStateChangedReceiver();
        mContext.registerReceiver(mBondStateChangedReceiver, filter);
        setMcpService(this);
        return true;
    }

    @Override
    protected boolean stop() {
        Log.i(TAG, "stop()");
        if (sMcpService == null) {
           Log.w(TAG, "stop() called before start()");
           return true;
        }
        // Step 8: Mark service as stopped
        setMcpService(null);
        // Cleanup native interface
        mNativeInterface.cleanup();
        mNativeInterface = null;
        mContext.unregisterReceiver(mBondStateChangedReceiver);
        // Clear AdapterService
        mAdapterService = null;
        mMaxConnectedAudioDevices = 1;
        return true;
    }

    private static synchronized void setMcpService(McpService instance) {
        if (DBG) {
            Log.d(TAG, "setMcpService(): set to: " + instance);
        }
        sMcpService = instance;
    }
   /**
   * Get the McpService instance
   * @return McpService instance
   */

    public static synchronized McpService getMcpService() {
        if (sMcpService == null) {
            Log.w(TAG, "getMcpService(): service is null");
            return null;
        }
        return sMcpService;
    }

    public static void clearMcpInstance () {
        Log.v(TAG, "clearing MCP instatnce");
        sInstance = null;
        Log.v(TAG, "After clearing MCP instatnce ");
    }

    public boolean MediaControlPointOpcodeUpdate(int feature) {
        Message msg = mHandler.obtainMessage();
        msg.what = MEDIA_CONTROL_POINT_OPCODES_SUPPORTED_UPDATE;
        msg.arg1 = feature;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean MediaStateUpdate(int state) {
        Message msg = mHandler.obtainMessage();
        msg.what = MEDIA_STATE_UPDATE;
        msg.arg1 = state;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean MediaPlayerNameUpdate(String name) {
        Message msg = mHandler.obtainMessage();
        msg.what = MEDIA_PLAYER_NAME_UPDATE;
        msg.obj = name;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean PlayingOrderSupportedUpdate(int support) {
        Message msg = mHandler.obtainMessage();
        msg.what = PLAYING_ORDER_SUPPORT_UPDATE;
        msg.arg1 = support;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean PlayingOrderUpdate(int support) {
        Message msg = mHandler.obtainMessage();
        msg.what = PLAYING_ORDER_UPDATE;
        msg.arg1 = support;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean TrackChangedUpdate(int status) {
        Message msg = mHandler.obtainMessage();
        msg.what = TRACK_CHANGED_UPDATE;
        msg.arg1 = status;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean TrackTitleUpdate(String title) {
        Message msg = mHandler.obtainMessage();
        msg.what = TRACK_TITLE_UPDATE;
        msg.obj = title;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean TrackDurationUpdate(int duration) {
        Message msg = mHandler.obtainMessage();
        msg.what = TRACK_DURATION_UPDATE;
        msg.arg1 = duration;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean TrackPositionUpdate(int position) {
        Message msg = mHandler.obtainMessage();
        msg.what = TRACK_POSITION_UPDATE;
        msg.arg1 = position;
        mHandler.sendMessage(msg);
        return true;
    }

    private boolean ContentControlID(int ccid) {
        Message msg = mHandler.obtainMessage();
        msg.what = CONTENT_CONTROL_ID_UPDATE;
        msg.arg1 = ccid;
        mHandler.sendMessage(msg);
        return true;
    }

    /**
     * Get the active device.
     *
     * @return the active device or null if no device is active
     */
    public BluetoothDevice getActiveDevice() {
        return mActiveDevice;
    }

    public int getControlContentID() {
        int ccid = 0;
        return ccid;
    }

    public void onConnectionStateChanged(BluetoothDevice device, int status) {
        Log.v(TAG, "onConnectionStateChanged: address=" + device.toString());
        if (status == 0)
            return;
        Message msg = mHandler.obtainMessage();
        msg.what = EVENT_TYPE_CONNECTION_STATE_CHANGED;
        msg.obj = device;
        msg.arg2 = status;
        mHandler.sendMessage(msg);
        return;
    }

    public boolean onMediaControlPointChangeReq(BluetoothDevice device, int state) {
        Message msg = mHandler.obtainMessage();
        msg.what = EVENT_TYPE_MEDIA_CONTROL_POINT_CHANGED;
        msg.arg1 = state;
        mHandler.sendMessage(msg);
        return true;
    }

    public boolean onTrackPositionChangeReq(int position) {
        Message msg = mHandler.obtainMessage();
        msg.what = EVENT_TYPE_TRACK_POSITION_CHANGED;
        msg.arg1 = position;
        mHandler.sendMessage(msg);
        return true;
    }

    public boolean onPlayingOrderChangeReq(int order) {
        Message msg = mHandler.obtainMessage();
        msg.what = EVENT_TYPE_PLAYING_ORDER_CHANGED;
        msg.arg1 = order;
        mHandler.sendMessage(msg);
        return true;
    }

    public boolean SetActiveDevices(List<BluetoothDevice> devices, int setId) {
        for (BluetoothDevice device : devices) {
            Message msg = mHandler.obtainMessage();
            msg.what = ACTIVE_DEVICE_CHANGE;
            msg.obj = device;
            msg.arg1 = setId;
            mHandler.sendMessage(msg);
        }
        return true;
    }

    public boolean OnMediaPlayerUpdate(int feature, int state,
               int playingOrderSupport, int playingOrder, String playerName) {
        ContentControlID(getControlContentID());
        MediaPlayerNameUpdate(playerName);
        MediaStateUpdate(state);
        MediaControlPointOpcodeUpdate(feature);
        PlayingOrderSupportedUpdate(playingOrderSupport);
        PlayingOrderUpdate(playingOrder);
        return true;
    }

    public boolean OnMediaStateUpdate(int state) {
        MediaStateUpdate(state);
        return true;
    }

    public boolean OnTrackUpdate(int status, int duration, String title) {
        TrackChangedUpdate(status);
        if (status != 0) {
            TrackTitleUpdate(title);
            TrackDurationUpdate(duration);
        }
        return true;
    }

    public boolean OnTrackPositionUpdate(int position) {
        TrackPositionUpdate(position);
       return true;
    }

    public boolean OnPlayingOrderUpdate(int order) {
        PlayingOrderUpdate(order);
        return true;
    }

    private class BondStateChangedReceiver extends BroadcastReceiver {
        @Override
        public void onReceive(Context context, Intent intent) {
            if (!BluetoothDevice.ACTION_BOND_STATE_CHANGED.equals(intent.getAction())) {
                return;
            }
            int state = intent.getIntExtra(BluetoothDevice.EXTRA_BOND_STATE,
                                           BluetoothDevice.ERROR);
            BluetoothDevice device = intent.getParcelableExtra(BluetoothDevice.EXTRA_DEVICE);
            Objects.requireNonNull(device, "ACTION_BOND_STATE_CHANGED with no EXTRA_DEVICE");
            if (sInstance != null)
                bondStateChanged(device, state);
        }
    }

    /**
     * Process a change in the bonding state for a device.
     *
     * @param device the device whose bonding state has changed
     * @param bondState the new bond state for the device. Possible values are:
     * {@link BluetoothDevice#BOND_NONE},
     * {@link BluetoothDevice#BOND_BONDING},
     * {@link BluetoothDevice#BOND_BONDED}.
     */
    @VisibleForTesting
    void bondStateChanged(BluetoothDevice device, int bondState) {
        if (DBG) {
            Log.d(TAG, "Bond state changed for device: " + device + " state: " + bondState);
        }
        // Remove state machine if the bonding for a device is removed
        if (bondState != BluetoothDevice.BOND_NONE) {
            return;
        }
        //update to lower layer
        Message msg = mHandler.obtainMessage();
        msg.what = BOND_STATE_CHANGE;
        msg.obj = device;
        msg.arg1 = bondState;
        mHandler.sendMessage(msg);
        return;
    }

     /** Handles MCS messages. */
    private final class McsMessageHandler extends Handler {
        private McsMessageHandler(Looper looper) {
            super(looper);
        }
        @Override
        public void handleMessage(Message msg) {
           if (DBG) Log.v(TAG, "McsMessageHandler: received message=" + msg.what);

            switch (msg.what) {

                case ACTIVE_DEVICE_CHANGE:
                    if (DBG) Log.v(TAG, "ACTIVE_DEVICE_CHANGE msg: " + (BluetoothDevice)msg.obj + " msg2 : " + msg.arg1);
                    mNativeInterface.setActiveDevice((BluetoothDevice)msg.obj, msg.arg1);
                break;
                case BOND_STATE_CHANGE:
                    if (DBG) Log.v(TAG, "BOND_STATE_CHANGE msg: " + (BluetoothDevice)msg.obj + " msg2 : " + msg.arg1);
                    mNativeInterface.bondStateChange((BluetoothDevice)msg.obj, msg.arg2);
                break;
                case PLAYING_ORDER_SUPPORT_UPDATE:
                    if (DBG) Log.v(TAG, "PLAYING_ORDER_SUPPORT_UPDATE msg: " + msg.arg1);
                    mNativeInterface.playingOrder(msg.arg1);
                break;
                case PLAYING_ORDER_UPDATE:
                    if (DBG) Log.v(TAG, "PLAYING_ORDER_UPDATE msg: " + msg.arg1);
                    mNativeInterface.playingOrder(msg.arg1);
                break;
                case MEDIA_CONTROL_POINT_OPCODES_SUPPORTED_UPDATE:
                    if (DBG) Log.v(TAG, "MEDIA_CONTROL_POINT_OPCODES_SUPPORTED_UPDATE msg: " + msg.arg1);
                    mNativeInterface.mediaControlPointOpcodeSupported(msg.arg1);
                break;
                case MEDIA_PLAYER_NAME_UPDATE:
                    if (DBG) Log.v(TAG, "MEDIA_PLAYER_NAME_UPDATE msg: " + (String)msg.obj);
                    String name = (String)msg.obj;
                    mNativeInterface.mediaPlayerName(name);
                break;
                case MEDIA_STATE_UPDATE:
                    if (DBG) Log.v(TAG, "MEDIA_STATE_UPDATE msg: " + msg.arg1);
                    mNativeInterface.mediaState(msg.arg1);
                break;
                case TRACK_CHANGED_UPDATE:
                    if (DBG) Log.v(TAG, "TRACK_CHANGED_UPDATE msg: " + msg.arg1);
                    mNativeInterface.trackChanged(msg.arg1);
                break;
                case TRACK_DURATION_UPDATE:
                    if (DBG) Log.v(TAG, "TRACK_DURATION_UPDATE msg: " + msg.arg1);
                    mNativeInterface.trackDuration(msg.arg1);
                break;
                case TRACK_POSITION_UPDATE:
                    if (DBG) Log.v(TAG, "TRACK_POSITION_UPDATE msg: " + msg.arg1);
                    mNativeInterface.trackPosition(msg.arg1);
                break;
                case TRACK_TITLE_UPDATE:
                    if (DBG) Log.v(TAG, "TRACK_TITLE_UPDATE msg: " + (String)msg.obj);
                    String title =  (String)msg.obj;
                    mNativeInterface.trackTitle(title);
                break;
                case EVENT_TYPE_CONNECTION_STATE_CHANGED:
                    if (DBG) Log.v(TAG, "EVENT_TYPE_CONNECTION_STATE_CHANGED msg: " + msg.arg1);
                     //update to APM
                break;
                case EVENT_TYPE_MEDIA_CONTROL_POINT_CHANGED:
                    if (DBG) Log.v(TAG, "EVENT_TYPE_MEDIA_CONTROL_POINT_CHANGED msg: " + msg.arg1);
                     //update to APM
                break;
                case EVENT_TYPE_PLAYING_ORDER_CHANGED:
                    if (DBG) Log.v(TAG, "EVENT_TYPE_PLAYING_ORDER_CHANGED msg: " + msg.arg1);
                    //update to APM
                break;
                case EVENT_TYPE_TRACK_POSITION_CHANGED:
                    if (DBG) Log.v(TAG, "EVENT_TYPE_TRACK_POSITION_CHANGED msg: " + msg.arg1);
                    //update to APM
                break;
                default:
                    Log.e(TAG, "unknown message! msg.what=" + msg.what);
                break;
            }
            Log.v(TAG, "Exit handleMessage");
        }
    }

    /**
     * Binder object: must be a static class or memory leak may occur.
     */

    static class McpBinder extends Binder implements IProfileServiceBinder {
        private McpService mService;

        private McpService getService() {
            if (!Utils.checkCaller()) {
                Log.w(TAG, "Mcp call not allowed for non-active user");
                return null;
            }

            if (mService != null && mService.isAvailable()) {
                return mService;
            }
            return null;
        }

        McpBinder(McpService svc) {
            mService = svc;
        }

        @Override
        public void cleanup() {
            mService = null;
        }
    }
}


