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

package com.android.bluetooth.cap;
//package com.android.bluetooth.apm;

import android.bluetooth.BluetoothHeadset;
import android.bluetooth.BluetoothA2dp;
import android.bluetooth.BluetoothCodecConfig;
import android.bluetooth.BluetoothCodecStatus;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothProfile;
import android.content.Intent;
import android.os.Looper;
import android.os.Message;
import android.util.Log;
import com.android.internal.util.IState;
import com.android.bluetooth.BluetoothStatsLog;
import com.android.bluetooth.btservice.ProfileService;
import com.android.internal.annotations.VisibleForTesting;
import com.android.internal.util.State;
import com.android.internal.util.StateMachine;
import java.util.UUID;
import android.bluetooth.BluetoothGattCallback;
import android.bluetooth.BluetoothGatt;
import android.bluetooth.BluetoothGattService;
import android.bluetooth.BluetoothGattCharacteristic;
import android.bluetooth.BluetoothGattDescriptor;
import java.io.FileDescriptor;
import java.io.PrintWriter;
import java.io.StringWriter;
import java.util.Scanner;
import android.os.SystemProperties;
import com.android.bluetooth.btservice.AdapterService;
import java.util.Objects;
import java.util.ArrayList;
import java.util.List;
import java.util.Iterator;
import com.android.bluetooth.apm.ApmConst;
import com.android.bluetooth.apm.StreamAudioService;
import com.android.bluetooth.vcp.VcpController;
import android.bluetooth.BluetoothVcp;

final class CapStateMachine extends StateMachine {
    private static final boolean DBG = true;
    private static final String TAG = "CapStateMachine";
    private String  mReconfig = "";
    public UUID uuid;
    static final int CONNECT = 1;
    static final int DISCONNECT = 2;
    static final int CSIP_CONNECTION_STATE_CHANGED = 3;
    static final int CSIP_LOCK_STATUS_LOCKED = 4;
    static final int CSIP_LOCK_STATUS_PARTIAL_LOCK = 5;
    static final int CSIP_LOCK_STATUS_DENIED = 6;
    static final int CSIP_LOCK_STATUS_RELEASED = 7;
    static final int CODEC_CONFIG_CHANGED = 8;
    static final int GATT_CONNECTION_STATE_CHANGED = 9;
    static final int GATT_CONNECTION_TIMEOUT = 10;
    @VisibleForTesting
    static final int STACK_EVENT = 101;
    private static final int CONNECT_TIMEOUT = 201;
    private static final int CSIP_LOCK_RELEASE_TIMEOUT = 301;
    private static final int CSIP_LOCK_TIMEOUT = 401;

    static final int GATT_CONNECTION_TIMEOUT_MS = 30000;
    static final int GATT_PEER_CONN_TIMEOUT = 8;
    @VisibleForTesting
    static int sConnectTimeoutMs = 30000;        // 30s
    static int sCsipLockReleaseTimeoutMs = 5000;  //TODO
    static int sCsipLockTimeoutMs = 5000;

    private final int CAP_MAX_BYTES = 100;

    private Disconnected mDisconnected;
    private Connecting mConnecting;
    private Disconnecting mDisconnecting;
    private Connected mConnected;
    private Streaming mStreaming;
    private int mMusicConnectionState = BluetoothProfile.STATE_DISCONNECTED;
    private int mLastMusicConnectionState = -1;

    private CapService mCapService;

    private CapNativeInterface mCapNativeInterface;
    private BluetoothGatt mBluetoothGatt;
    private final BluetoothDevice mDevice;
    private BluetoothDevice mGroupAddress;
    private boolean mIsMusicPlaying = false;
    private VcpController mVcpController;
    private BluetoothCodecStatus mCodecStatus;

    static final int CONTEXT_TYPE_UNKNOWN = 0;
    static final int CONTEXT_TYPE_MUSIC = 1;

    static final int PROFILE_TYPE_UNKNOWN = 0;
    static final int PROFILE_TYPE_TMAP = 1;
    static final int PROFILE_TYPE_BAP = 2;

    private int mContextTypeToDisconnect = CONTEXT_TYPE_UNKNOWN;
    private int mCurrentContextType = CONTEXT_TYPE_UNKNOWN;
    private int mProfileType = PROFILE_TYPE_UNKNOWN;
    private int mPreferredContext = CONTEXT_TYPE_UNKNOWN;

    private boolean IsDisconnectRequested = false;
    private boolean IsReconfigRequested = false;
    private int mCsipConnectionState = BluetoothProfile.STATE_DISCONNECTED;
    private boolean mDeviceLocked = false;
    private boolean mCsipLockRequested = false;
    private boolean mIsDeviceWhitelisted = false;
    private int mSetId;
    private boolean mCapMTUChangeRequested = false;
    private int cached_state;

    CapStateMachine(BluetoothDevice device, CapService capService,
                     CapNativeInterface capNativeInterface, Looper looper) {
        super(TAG, looper);
        setDbg(DBG);
        mDevice = device;
        mCapService = capService;
        mCapNativeInterface = capNativeInterface;

        mDisconnected = new Disconnected();
        mConnecting = new Connecting();
        mDisconnecting = new Disconnecting();
        mConnected = new Connected();
        mStreaming = new Streaming();

        addState(mDisconnected);
        addState(mConnecting);
        addState(mDisconnecting);
        addState(mConnected);
        addState(mStreaming);

        mCurrentContextType = CONTEXT_TYPE_UNKNOWN;
        mDeviceLocked = false;
        IsDisconnectRequested = false;
        IsReconfigRequested = false;
        mIsDeviceWhitelisted = false;
        setInitialState(mDisconnected);
        mSetId = -1;
        cached_state = -1;
        mCapMTUChangeRequested = false;

        if (mBluetoothGatt != null) {
            Log.e(TAG, "disconnect gatt");
            mBluetoothGatt.disconnect();
            mBluetoothGatt.close();
            mBluetoothGatt = null;
        }
    }

    static CapStateMachine make(BluetoothDevice device, CapService capService,
                                  CapNativeInterface capNativeInterface, Looper looper) {
        Log.i(TAG, "make cap for device " + device);
        CapStateMachine capSm = new CapStateMachine(device, capService, capNativeInterface,
                                                    looper);
        capSm.start();
        return capSm;
    }

    public void doQuit() {
        log("doQuit for device " + mDevice);
        if (mIsMusicPlaying) {
            // Stop if audio is still playing
            log("doQuit: stopped Music playing " + mDevice);
            mIsMusicPlaying = false;
            //MCP will pick state from player but still we need to update device's playing state to MCP ? check if this is used by MCP else remove.
            //mStreamAudioService.setMcpAudioState(BluetoothA2dp.STATE_NOT_PLAYING, mDevice);
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            if (service != null)
                service.onStreamStateChange(mDevice, BluetoothA2dp.STATE_NOT_PLAYING, CONTEXT_TYPE_MUSIC);
        }
        quitNow();
    }

    public void cleanup() {
        log("cleanup for device " + mDevice);
    }

    private final BluetoothGattCallback mGattCallback = new BluetoothGattCallback() {
        @Override
        public void onConnectionStateChange(BluetoothGatt gatt, int status, int newState) {
            Log.i(TAG, "onConnectionStateChange: Status: " + status + " newState: " + newState);
            if (status == BluetoothGatt.GATT_SUCCESS) {
                if (newState == BluetoothProfile.STATE_CONNECTED) {
                    mBluetoothGatt.requestMtu(CAP_MAX_BYTES);
                    mCapMTUChangeRequested = true;
                    cached_state = newState;
                } else {
                    if (mCapMTUChangeRequested == true) {
                        mCapMTUChangeRequested = false;
                    }

                    if (cached_state != -1) {
                        cached_state = -1;
                    }

                    Message m = obtainMessage(GATT_CONNECTION_STATE_CHANGED);
                    m.obj = newState;
                    sendMessage(m);
                }
            } else if (status == GATT_PEER_CONN_TIMEOUT) {
                BluetoothDevice target = gatt.getDevice();
                Log.i(TAG, "[CAP] remote side disconnection, for device add in BG WL: " +target);
                mBluetoothGatt.close();
                mBluetoothGatt = target.connectGatt(mCapService, true, mGattCallback, BluetoothDevice.TRANSPORT_LE, 7);
                mIsDeviceWhitelisted = true;
            } else {
                Log.i(TAG, "[CAP] Failed to connect GATT server.");
            }
        }

        @Override
        public void onMtuChanged(BluetoothGatt gatt, int mtu, int status) {
            log("onMtuChanged: mtu: " + mtu +
                " mCapMTUChangeRequested: " + mCapMTUChangeRequested +
                " cached_state: " + cached_state);
            if (mCapMTUChangeRequested == true) {
                if (cached_state != -1) {
                    Message m = obtainMessage(GATT_CONNECTION_STATE_CHANGED);
                    m.obj = cached_state;
                    sendMessage(m);
                    mCapMTUChangeRequested = false;
                    cached_state = -1;
                }
            } else {
                log("onMtuChanged: Remote initiated trigger");
                //Do nothing
            }
        }
    };

    @VisibleForTesting
    class Disconnected extends State {
        @Override
        public void enter() {
            //Disconnect unicast VCP 1st
            mVcpController = VcpController.getVcpController();
            if (mVcpController != null) {
                Log.d(TAG, "Disconnect VCP for " + mDevice);
                mVcpController.disconnect(mDevice, BluetoothVcp.MODE_UNICAST);
            } else {
                Log.d(TAG, "mVcpController is null");
            }

            Message currentMessage = getCurrentMessage();
            Log.i(TAG, "Enter Disconnected(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            synchronized (this) {
                mMusicConnectionState = BluetoothProfile.STATE_DISCONNECTED;
            }
            removeDeferredMessages(DISCONNECT);
            removeMessages(CSIP_LOCK_RELEASE_TIMEOUT);
            removeMessages(GATT_CONNECTION_TIMEOUT);
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            if (mLastMusicConnectionState != -1) {
                // Don't broadcast during startup
                if (mIsMusicPlaying) {
                    Log.i(TAG, "Disconnected: stop playing: " + mDevice);
                    mIsMusicPlaying = false;
                    service.onStreamStateChange(mDevice, BluetoothA2dp.STATE_NOT_PLAYING, CONTEXT_TYPE_MUSIC);
                    //mCapService.setMcpAudioState(BluetoothA2dp.STATE_NOT_PLAYING, mDevice); // To be checked
                }
                // ensure when one device is disconnected, need to update the channel mode.
                mCapService.updateLeaChannelMode(BluetoothA2dp.STATE_NOT_PLAYING, mDevice);
                //Unlock, device state changed from connected to disconnected
                if (mDevice.getBondState() == BluetoothDevice.BOND_NONE) {
                    Log.i(TAG, "Device is unpaired, update disconnected to APM" + mDevice);
                    if (mCapService.isPeerDeviceConnected(mDevice, mSetId)) {
                        Log.d(TAG, "Peer device is already connected, not last member ");
                        service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
                    } else {
                        Log.d(TAG, "Last member to disconnect");
                        service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, true);
                    }
                    mDeviceLocked = false;
                    //assuming disconneted state we are moving hence update CapDevice hash map
                    mCapService.handleCapDeviceStateChange(mDevice, BluetoothProfile.STATE_DISCONNECTED, mSetId);
                } else if (mDeviceLocked) {
                    Log.i(TAG, "Access RELEASED for device " + mDevice);
                    List<BluetoothDevice> members = new ArrayList<BluetoothDevice>();
                    members.add(mDevice);
                    mCapService.getCsipManager().setLock(mSetId, members, mCapService.getCsipManager().UNLOCK);
                    mDeviceLocked = false;
                } else if (mCsipConnectionState == BluetoothProfile.STATE_CONNECTED) {
                    Log.i(TAG, "Device access is already RELEASED, Go for DeviceGroup Disconnect " + mDevice);
                    mCapService.getCsipManager().disconnectCsip(mDevice);
                } else {
                    if (mBluetoothGatt != null && !mIsDeviceWhitelisted) {
                        Log.d(TAG, "remove other devices from BG WL");
                        mCapService.removePeersFromBgWl(mDevice, mSetId);
                        Log.i(TAG, "Go for GATT Disconnect " + mDevice);
                        mBluetoothGatt.disconnect();
                    } else {
                        Log.d(TAG, "mBluetoothGatt is NULL or device is in BG WL ");
                        if (mCapService.isPeerDeviceConnected(mDevice, mSetId)) {
                            Log.d(TAG, "Peer device is already connected, not last member ");
                            service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
                        } else {
                            Log.d(TAG, "Last member to disconnect");
                            if (!mIsDeviceWhitelisted) {
                                mCapService.removePeersFromBgWl(mDevice, mSetId);
                                Log.d(TAG, "remove other devices from BG WL");
                            }
                            service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, true);
                        }
                        //assuming disconnected state we are moving hence update CapDevice hash map
                        mCapService.handleCapDeviceStateChange(mDevice, BluetoothProfile.STATE_DISCONNECTED, mSetId);
                    }
                }
            }
        }

        @Override
        public void exit() {
            Message currentMessage = getCurrentMessage();
            log("Exit Disconnected(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            mLastMusicConnectionState = BluetoothProfile.STATE_DISCONNECTED;
        }

        @Override
        public boolean processMessage(Message message) {
            log("Disconnected process message(" + mDevice + "): "
                    + messageWhatToString(message.what));

            switch (message.what) {
                case CONNECT: {
                    mCurrentContextType = message.arg1;
                    mProfileType = message.arg2;
                    mPreferredContext = (int)message.obj;
                    Log.i(TAG, "Connecting " + contextTypeToString(mCurrentContextType) + "to " + mDevice);
                    if (mCapService.IsLockSupportAvailable(mDevice)) {
                        Log.d(TAG, "Exclusive Access support available, go for GATT connect");
                        //if lock support available then go for CSIP connect
                        mBluetoothGatt = mDevice.connectGatt(mCapService, false, mGattCallback, BluetoothDevice.TRANSPORT_LE, 7);
                        sendMessageDelayed(GATT_CONNECTION_TIMEOUT, GATT_CONNECTION_TIMEOUT_MS);
                        transitionTo(mConnecting);
                        break;
                    } else {
                        Log.d(TAG, "Exclusive Access support not available, go for GATT connect");
                        mBluetoothGatt = mDevice.connectGatt(mCapService, false, mGattCallback, BluetoothDevice.TRANSPORT_LE, 7);
                        sendMessageDelayed(GATT_CONNECTION_TIMEOUT, GATT_CONNECTION_TIMEOUT_MS);
                        transitionTo(mConnecting);
                        /*if (!mCapNativeInterface.connectCap(mDevice, message.arg1, message.arg2, (int)message.obj)) {
                            Log.e(TAG, "Disconnected: error connecting to " + mDevice);
                            break;
                        }
                        transitionTo(mConnecting);*/
                    }
                } break;

                case GATT_CONNECTION_STATE_CHANGED: {
                    removeMessages(GATT_CONNECTION_TIMEOUT);
                    int st = (int)message.obj;
                    if (st == BluetoothProfile.STATE_DISCONNECTED) {
                        Log.d(TAG, "GATT Disconnected");
                        mIsDeviceWhitelisted = false;
                        StreamAudioService service = StreamAudioService.getStreamAudioService();
                        if (mCapService.isPeerDeviceConnected(mDevice, mSetId)) {
                            Log.d(TAG, "Peer device is already connected, not last member ");
                            service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
                        } else {
                            Log.d(TAG, "Last member to disconnect");
                            service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, true);
                        }
                        //assuming disconneted state we are moving hence update CapDevice hash map
                        mCapService.handleCapDeviceStateChange(mDevice, BluetoothProfile.STATE_DISCONNECTED, mSetId);
                        mBluetoothGatt.close();
                    } else if (st == BluetoothProfile.STATE_CONNECTED) {
                        mIsDeviceWhitelisted = false;
                        Log.d(TAG, "GATT connected from background, go for profile connection");
                        if (!mCapNativeInterface.connectCap(mDevice, mCurrentContextType, mProfileType, mPreferredContext)) {
                            Log.e(TAG, "Disconnected: error connecting to " + mDevice);
                            break;
                        }
                        transitionTo(mConnecting);
                        break;
                    }
                } break;

                case DISCONNECT:
                    Log.w(TAG, "Disconnected: DISCONNECT ignored: " + mDevice);
                    break;

                case GATT_CONNECTION_TIMEOUT: {
                    Log.d(TAG, "GATT connection Timeout");
                    break;
                }

                case CSIP_CONNECTION_STATE_CHANGED:
                    int state = (int)message.obj;
                    if (state == BluetoothProfile.STATE_DISCONNECTED)
                        mCsipConnectionState = BluetoothProfile.STATE_DISCONNECTED;
                    if (mBluetoothGatt != null)
                        mBluetoothGatt.disconnect();
                    break;

                case CSIP_LOCK_STATUS_RELEASED: {
                    removeMessages(CSIP_LOCK_RELEASE_TIMEOUT);
                    //disconnect CSIP
                    int value = (int)message.arg1;
                    Log.d(TAG, "Exclusive Access state changed:" + value);
                    if (value == mCapService.getCsipManager().UNLOCK) {
                        if (mCsipConnectionState == BluetoothProfile.STATE_CONNECTED) {
                           mCapService.getCsipManager().disconnectCsip(mDevice);
                        }
                    }
                    mCsipLockRequested = false;
                    mDeviceLocked = false;
                    break;
                }

                case STACK_EVENT:
                    CapStackEvent event = (CapStackEvent) message.obj;
                    log("Disconnected: stack event: " + event);
                    if (!mDevice.equals(event.device)) {
                        Log.wtf(TAG, "Device(" + mDevice + "): event mismatch: " + event);
                    }
                    switch (event.type) {
                        case CapStackEvent.EVENT_TYPE_CONNECTION_STATE_CHANGED:
                            processConnectionEvent(event.valueInt1, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_CODEC_CONFIG_CHANGED:
                            processCodecConfigEvent(event.codecStatus, event.valueInt2);
                            break;
                        default:
                            Log.e(TAG, "Disconnected: ignoring stack event: " + event);
                            break;
                    }
                    break;
                default:
                    return NOT_HANDLED;
            }
            return HANDLED;
        }

        // in Disconnected state
        private void processConnectionEvent(int state, int contextType) {
            switch (state) {
                case CapStackEvent.CONNECTION_STATE_DISCONNECTED:
                    Log.w(TAG, "Ignore CAP DISCONNECTED event: " + mDevice);
                    break;
                case CapStackEvent.CONNECTION_STATE_CONNECTING:{
                        // Reject the connection and stay in Disconnected state itself
                        Log.w(TAG, "Incoming A2DP Connecting request rejected: " + mDevice);
                        mCapNativeInterface.disconnectCap(mDevice, contextType);
                    }
                    break;
                case CapStackEvent.CONNECTION_STATE_CONNECTED: {//Shouldn't come
                    Log.w(TAG, "CAP Connected from Disconnected state: " + mDevice);
                    // Reject the connection and stay in Disconnected state itself
                    Log.w(TAG, "Incoming CAP Connected request rejected: " + mDevice);
                    mCapNativeInterface.disconnectCap(mDevice, contextType);
                    }
                    break;
                case CapStackEvent.CONNECTION_STATE_DISCONNECTING:
                    Log.w(TAG, "Ignore A2DP DISCONNECTING event: " + mDevice);
                    break;
                default:
                    Log.e(TAG, "Incorrect state: " + state + " device: " + mDevice);
                    break;
            }
        }
    }

    @VisibleForTesting
    class Connecting extends State {
        @Override
        public void enter() {
            //Connect unicast VCP 1st
            mVcpController = VcpController.getVcpController();
            if (mVcpController != null) {
                Log.d(TAG, "Connect VCP for " + mDevice);
                mVcpController.connect(mDevice, BluetoothVcp.MODE_UNICAST);
            } else {
                Log.d(TAG, "mVcpController is null");
            }

            Message currentMessage = getCurrentMessage();
            Log.i(TAG, "Enter Connecting(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            sendMessageDelayed(CONNECT_TIMEOUT, sConnectTimeoutMs);
            //this context type here is global context type, if not based on current
            //and prev states per context, form this contextType here
            synchronized (this) {
                mMusicConnectionState = BluetoothProfile.STATE_CONNECTING;
            }
            mSetId = mCapService.getCsipManager().getCsipSetId(mDevice, null /*CAP_UUID*/); //TODO: UUID what to set ?
            mGroupAddress = mCapService.getGroup(mDevice);
            Log.d(TAG, "Group bd address  " + mGroupAddress);
            mCapService.handleCapDeviceStateChange(mDevice, mMusicConnectionState, mSetId);
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            if (mCapService.isPeerDeviceConnected(mDevice, mSetId)) {
                Log.d(TAG, "Peer device is already connected, not first member ");
                service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
            } else {
                Log.d(TAG, "First member of group to connect");
                service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, true);
            }
        }

        @Override
        public void exit() {
            Message currentMessage = getCurrentMessage();
            log("Exit Connecting(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            mLastMusicConnectionState = BluetoothProfile.STATE_CONNECTING;
            removeMessages(CONNECT_TIMEOUT);
        }

        @Override
        public boolean processMessage(Message message) {
            log("Connecting process message(" + mDevice + "): "
                    + messageWhatToString(message.what));

            switch (message.what) {
                case CONNECT:
                    deferMessage(message); // Do we need to defer this ? It shouldn't have come.
                    break;
                case CONNECT_TIMEOUT: {
                    Log.w(TAG, "Connecting connection timeout: " + mDevice);
                    //check if CSIP is connected
                    if (mCsipConnectionState == BluetoothProfile.STATE_CONNECTED)
                        mCapService.getCsipManager().disconnectCsip(mDevice);
                    mCapNativeInterface.disconnectCap(mDevice, mCurrentContextType);
                    CapStackEvent event =
                            new CapStackEvent(CapStackEvent.EVENT_TYPE_CONNECTION_STATE_CHANGED);
                    event.device = mDevice;
                    event.valueInt1 = CapStackEvent.CONNECTION_STATE_DISCONNECTED;
                    event.valueInt2 = mCurrentContextType;
                    sendMessage(STACK_EVENT, event);
                    break;
                }
                case DISCONNECT: {
                    // Cancel connection, shouldn't come
                    mContextTypeToDisconnect = (int)message.obj;
                    //check if disconnect is for individual context type
                    Log.i(TAG, "Connecting: connection canceled to " + mDevice);
                    mCapNativeInterface.disconnectCap(mDevice, mContextTypeToDisconnect);
                    if ((mMusicConnectionState == BluetoothProfile.STATE_CONNECTING)) {
                        //disconnect is for both context type then disconnect CSIP
                        if (mCsipConnectionState == BluetoothProfile.STATE_CONNECTED)
                            mCapService.getCsipManager().disconnectCsip(mDevice);
                    }
                    transitionTo(mDisconnected);
                    break;
                }

                case GATT_CONNECTION_STATE_CHANGED: {
                    removeMessages(GATT_CONNECTION_TIMEOUT);
                    int st = (int)message.obj;
                    if (st == BluetoothProfile.STATE_CONNECTED) {
                        mIsDeviceWhitelisted = false;
                        Log.d(TAG, "GATT connected, go for connect");
                        if (!mCapNativeInterface.connectCap(mDevice, mCurrentContextType, mProfileType, mPreferredContext)) {
                            Log.e(TAG, "Disconnected: error connecting to " + mDevice);
                            break;
                        }
                    } else if (st == BluetoothProfile.STATE_DISCONNECTED) {
                        Log.d(TAG, "GATT Disconnected");
                        mIsDeviceWhitelisted = false;
                        StreamAudioService service = StreamAudioService.getStreamAudioService();
                        service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
                        transitionTo(mDisconnected);
                    }
                    /*if (st == BluetoothProfile.STATE_CONNECTED) {
                        Log.d(TAG, "GATT connected, go for DeviceGroup connect");
                        mCapService.getCsipManager().connectCsip(mDevice);
                    } else if (st == BluetoothProfile.STATE_DISCONNECTED) {
                        Log.d(TAG, "GATT Disconnected");
                        StreamAudioService service = StreamAudioService.getStreamAudioService();
                        service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
                    }*/
                } break;

                case GATT_CONNECTION_TIMEOUT: {
                    Log.d(TAG, "GATT connection Timeout");
                    if (mCapService.isPeerDeviceConnected(mDevice, mSetId)) {
                        Log.d(TAG, "Peer device is connected, add to BG WL");
                        mIsDeviceWhitelisted = true;
                        mBluetoothGatt.close();
                        mBluetoothGatt = mDevice.connectGatt(mCapService, true, mGattCallback, BluetoothDevice.TRANSPORT_LE, 7);
                    } else {
                        Log.d(TAG, "No member is in connected state, do not add in BG WL");
                        mIsDeviceWhitelisted = false;
                    }
                    transitionTo(mDisconnected);
                    break;
                }

                case CSIP_CONNECTION_STATE_CHANGED: { 
                    int state = (int)message.obj;
                    if (state == BluetoothProfile.STATE_CONNECTED) {
                        Log.e(TAG, "DeviceGroup Connected to  " + mDevice);
                        mCsipConnectionState = BluetoothProfile.STATE_CONNECTED;
                        mSetId = mCapService.getCsipManager().getCsipSetId(mDevice, null /*CAP_UUID*/); //TODO: UUID what to set ?
                        Iterator<BluetoothDevice> i = mCapService.getCsipManager().getSetMembers(mSetId).iterator();
                        List<BluetoothDevice> members = new ArrayList<BluetoothDevice>();
                        if (i != null) {
                            while (i.hasNext()) {
                                BluetoothDevice device = i.next();
                                if (mCapService.getCsipConnectionState(device) == BluetoothProfile.STATE_CONNECTED) {
                                    members.add(device);
                                }
                            }
                        }
                        //setlockvalue takes device list
                        mCsipLockRequested = true;
                        mCapService.getCsipManager().setLock(mSetId, members, mCapService.getCsipManager().LOCK);
                    } else {
                        Log.e(TAG, "DeviceGroup Connection failed to  " + mDevice);
                        mCsipConnectionState = BluetoothProfile.STATE_DISCONNECTED;
                        mCsipLockRequested = false;
                        mDeviceLocked = false;
                        transitionTo(mDisconnected);
                    }
                    break;
                }

                case CSIP_LOCK_STATUS_LOCKED: {
                    mCsipLockRequested = false;
                    int value = (int)message.arg1;
                    Log.d(TAG, "Exclusive Access state changed:" + value);
                    int setId = (int)message.obj;
                    int st = mCapService.getCsipConnectionState(mDevice);
                    if ((mDeviceLocked && st == BluetoothProfile.STATE_CONNECTED)) {
                        Log.w(TAG, "Device access is already granted and DeviceGroup is in connected state");
                        break;
                    }
                    if (value == mCapService.getCsipManager().LOCK) {
                        mDeviceLocked = true;
                        if (!mCapNativeInterface.connectCap(mDevice, mCurrentContextType, mProfileType, mPreferredContext)) {
                            Log.e(TAG, "Disconnected: error connecting to " + mDevice);
                            mCapService.getCsipManager().disconnectCsip(mDevice);
                            transitionTo(mDisconnected);
                            break;
                        }
                    } else {
                        mDeviceLocked = false;
                        Log.w(TAG, "Exclusive Access failed to " + setId);
                        transitionTo(mDisconnected);
                    }
                    break;
                }

                case CSIP_LOCK_STATUS_PARTIAL_LOCK: {
                    //check if requested lock is from this device
                    if (mCsipLockRequested) {
                        int value = (int)message.arg1;
                        Log.d(TAG, "Exclusive Access state changed:" + value);
                        int setId = (int)message.obj;
                        int st = mCapService.getCsipConnectionState(mDevice);
                        if (mDeviceLocked && st == BluetoothProfile.STATE_CONNECTED) {
                            Log.w(TAG, "Device access is already granted and DeviceGroup is in connected state");
                            break;
                        }
                        if (value == mCapService.getCsipManager().LOCK) {
                            mDeviceLocked = true;
                            if (!mCapNativeInterface.connectCap(mDevice, mCurrentContextType, mProfileType, mPreferredContext)) {
                                Log.e(TAG, "Disconnected: error connecting to " + mDevice);
                                mCapService.getCsipManager().disconnectCsip(mDevice);
                                transitionTo(mDisconnected);
                                break;
                            }
                        } else {
                            mDeviceLocked = false;
                            Log.w(TAG, "Exclusive Access failed to " + setId);
                            transitionTo(mDisconnected);
                        }
                        mCsipLockRequested = false;
                    } else {
                        //lock is not requested from this device TODO: check if
                        Log.d(TAG, "Exclusive Access is not requested from this device: " + mDevice);
                        mDeviceLocked = true;
                    }
                }
                break;

                case CSIP_LOCK_RELEASE_TIMEOUT:
                    //TODO: lock release individual ?
                    Log.d(TAG, "Exclusive Access timeout to " + mDevice);
                    List<BluetoothDevice> set = new ArrayList<BluetoothDevice>();
                    set.add(mDevice);
                    mCapService.getCsipManager().setLock(mSetId, set, mCapService.getCsipManager().UNLOCK);
                    mDeviceLocked = false;
                    break;

                case CSIP_LOCK_STATUS_DENIED:
                    //lock denied fail connection
                    Log.e(TAG, "DeviceGroup Connection failed to  " + mDevice);
                    mCsipLockRequested = false;
                    mDeviceLocked = false;
                    break;

                case CSIP_LOCK_STATUS_RELEASED:
                    removeMessages(CSIP_LOCK_RELEASE_TIMEOUT);
                    mCsipLockRequested = false;
                    mDeviceLocked = false;
                    break;

                case STACK_EVENT:
                    CapStackEvent event = (CapStackEvent) message.obj;
                    log("Connecting: stack event: " + event);
                    if (!mDevice.equals(event.device)) {
                        Log.wtf(TAG, "Device(" + mDevice + "): event mismatch: " + event);
                    }
                    switch (event.type) {
                        case CapStackEvent.EVENT_TYPE_CONNECTION_STATE_CHANGED:
                            processConnectionEvent(event.valueInt1, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_CODEC_CONFIG_CHANGED:
                            processCodecConfigEvent(event.codecStatus, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_AUDIO_STATE_CHANGED:
                            break;
                        default:
                            Log.e(TAG, "Connecting: ignoring stack event: " + event);
                            break;
                    }
                    break;
                default:
                    return NOT_HANDLED;
            }
            return HANDLED;
        }

        // in Connecting state
        private void processConnectionEvent(int state, int contextType) {
            switch (state) {
                case CapStackEvent.CONNECTION_STATE_DISCONNECTED: {
                    Log.w(TAG, "Connecting device disconnected: " + mDevice);
                    transitionTo(mDisconnected);
                } break;

                case CapStackEvent.CONNECTION_STATE_CONNECTED: {
                    // start lock release timer  TODO:when CSIP support is available
                    //sendMessageDelayed(CSIP_LOCK_RELEASE_TIMEOUT, sCsipLockReleaseTimeoutMs);
                    transitionTo(mConnected);
                } break;

                case CapStackEvent.CONNECTION_STATE_CONNECTING:
                    // Ignored - probably an event that the outgoing connection was initiated
                    break;
                case CapStackEvent.CONNECTION_STATE_DISCONNECTING: {
                    Log.w(TAG, "Connecting device disconnecting: " + mDevice);
                    transitionTo(mDisconnecting);
                } break;

                default:
                    Log.e(TAG, "Incorrect event: " + state);
                    break;
            }
        }
    }

    @VisibleForTesting
    class Disconnecting extends State {
        @Override
        public void enter() {
            //Disconnect unicast VCP 1st
            mVcpController = VcpController.getVcpController();
            if (mVcpController != null) {
                Log.d(TAG, "Disconnect VCP for " + mDevice);
                mVcpController.disconnect(mDevice, BluetoothVcp.MODE_UNICAST);
            } else {
                Log.d(TAG, "mVcpController is null");
            }

            Message currentMessage = getCurrentMessage();
            Log.i(TAG, "Enter Disconnecting(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            sendMessageDelayed(CONNECT_TIMEOUT, sConnectTimeoutMs);
            synchronized (this) {
               mMusicConnectionState = BluetoothProfile.STATE_DISCONNECTING;
            }
            mCapService.handleCapDeviceStateChange(mDevice, mMusicConnectionState, mSetId);
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            if (mCapService.isPeerDeviceConnected(mDevice, mSetId)) {
                Log.d(TAG, "Peer device is already connected, not last member ");
                service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
            } else {
                Log.d(TAG, "Last member to disconnect");
                service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, true);
            }
        }

        @Override
        public void exit() {
            Message currentMessage = getCurrentMessage();
            log("Exit Disconnecting(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            if (mCurrentContextType == CONTEXT_TYPE_MUSIC) {
                mLastMusicConnectionState = BluetoothProfile.STATE_DISCONNECTING;
            }
            removeMessages(CONNECT_TIMEOUT);
        }

        @Override
        public boolean processMessage(Message message) {
            log("Disconnecting process message(" + mDevice + "): "
                    + messageWhatToString(message.what));

            switch (message.what) {
                case CONNECT:
                    deferMessage(message);
                    break;
                case CONNECT_TIMEOUT: {
                    Log.w(TAG, "Disconnecting connection timeout: " + mDevice);
                    mCapNativeInterface.disconnectCap(mDevice, mCurrentContextType);
                    CapStackEvent event =
                            new CapStackEvent(CapStackEvent.EVENT_TYPE_CONNECTION_STATE_CHANGED);
                    event.device = mDevice;
                    event.valueInt1 = CapStackEvent.CONNECTION_STATE_DISCONNECTED;
                    event.valueInt2 = mCurrentContextType;
                    sendMessage(STACK_EVENT, event);
                    break;
                }
                case DISCONNECT:
                    deferMessage(message);
                    break;
                case STACK_EVENT:
                    CapStackEvent event = (CapStackEvent) message.obj;
                    log("Disconnecting: stack event: " + event);
                    if (!mDevice.equals(event.device)) {
                        Log.wtf(TAG, "Device(" + mDevice + "): event mismatch: " + event);
                    }
                    switch (event.type) {
                        case CapStackEvent.EVENT_TYPE_CONNECTION_STATE_CHANGED:
                            processConnectionEvent(event.valueInt1, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_CODEC_CONFIG_CHANGED:
                            processCodecConfigEvent(event.codecStatus, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_AUDIO_STATE_CHANGED:
                        default:
                            Log.e(TAG, "Disconnecting: ignoring stack event: " + event);
                            break;
                    }
                    break;

                default:
                    return NOT_HANDLED;
            }
            return HANDLED;
        }

        // in Disconnecting state
        private void processConnectionEvent(int event, int contextType) {
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            switch (event) {
                case CapStackEvent.CONNECTION_STATE_DISCONNECTED: {
                    Log.w(TAG, "Disconnecting device disconnected " + mDevice);
                    //TODO: change later when voice case is added
                    transitionTo(mDisconnected);
                } break;

                case CapStackEvent.CONNECTION_STATE_CONNECTED: {
                    //TODO:sendMessageDelayed(CSIP_LOCK_RELEASE_TIMEOUT, sCsipLockReleaseTimeoutMs);
                    // Reject the connection and stay in Disconnecting state
                    Log.w(TAG, "Incoming CAP Connected request rejected: " + mDevice);
                    mCapNativeInterface.disconnectCap(mDevice, contextType);
                } break;

                case CapStackEvent.CONNECTION_STATE_DISCONNECTING:
                    service.onConnectionStateChange(mDevice, BluetoothProfile.STATE_DISCONNECTING, CONTEXT_TYPE_MUSIC, false);
                    Log.d(TAG, "Updating disconnecting state to APM " + mDevice);
                    IsDisconnectRequested = false;
                    // We are already disconnecting, do nothing
                    break;
                default:
                    Log.e(TAG, "Incorrect event: " + event);
                    break;
            }
        }
    }

    @VisibleForTesting
    class Connected extends State {
        @Override
        public void enter() {
            Message currentMessage = getCurrentMessage();
            Log.i(TAG, "Enter Connected(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            synchronized (this) {
                mMusicConnectionState = BluetoothProfile.STATE_CONNECTED;
            }
            mCapService.handleCapDeviceStateChange(mDevice, mMusicConnectionState, mSetId);
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            removeDeferredMessages(CONNECT);
            if (mCapService.isPeerDeviceConnected(mDevice, mSetId)) {
                Log.d(TAG, "Peer device is already connected, not first member ");
                service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, false);
            } else {
                Log.d(TAG, "First member of group to connect");
                service.onConnectionStateChange(mDevice, mMusicConnectionState, CONTEXT_TYPE_MUSIC, true);
            }
            service.onStreamStateChange(mDevice, BluetoothA2dp.STATE_NOT_PLAYING, CONTEXT_TYPE_MUSIC);
            // Each time a device connects, we want to re-check if it supports optional
            // codecs (perhaps it's had a firmware update, etc.) and save that state if
            // it differs from what we had saved before.
            //mCapService.updateOptionalCodecsSupport(mDevice);
        }

        @Override
        public void exit() {
            Message currentMessage = getCurrentMessage();
            log("Exit Connected(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            mLastMusicConnectionState = BluetoothProfile.STATE_CONNECTED;
        }

        @Override
        public boolean processMessage(Message message) {
            log("Connected process message(" + mDevice + "): " + messageWhatToString(message.what));

            switch (message.what) {
                case CONNECT: {
                    Log.w(TAG, "Connected: CONNECT ignored: " + mDevice);
                } break;

                case DISCONNECT: {//disconnect request goes individual
                    IsDisconnectRequested = true;
                    mIsDeviceWhitelisted = false;
                    mContextTypeToDisconnect = (int)message.obj;
                    //check if disconnect is for individual context type
                    Log.i(TAG, "Disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                    if (!mCapNativeInterface.disconnectCap(mDevice, mContextTypeToDisconnect)) { // this context Type is passed in disconnect api from APM
                        Log.e(TAG, "error disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                        transitionTo(mDisconnected);
                        break;
                    }
                    transitionTo(mDisconnecting);
                    /*mSetId = mSetCoordinator.getRemoteDeviceSetId(mDevice, null); // TODO: UUID ?
                    List<BluetoothDevice> members = new ArrayList<BluetoothDevice>();
                    members.add(mDevice);
                    //setlockvalue takes device list
                    mCsipLockRequested = true;
                    mDeviceLocked = false;
                    mSetCoordinator.setLockValue(mCapService.mCsipAppId, mSetId, members, BluetoothCsip.LOCK);*/
                } break;

                case CSIP_LOCK_STATUS_LOCKED: {
                    mCsipLockRequested = false;
                    int value = (int)message.arg1;
                    int setId = (int)message.obj;
                    int st = mCapService.getCsipConnectionState(mDevice);
                    Log.d(TAG, "Exclusive Access state changed:" + value);
                    if (value == mCapService.getCsipManager().LOCK) {
                        mDeviceLocked = true;
                        if (IsDisconnectRequested) {
                            Log.i(TAG, "Disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                            if (!mCapNativeInterface.disconnectCap(mDevice, mContextTypeToDisconnect)) { // this context Type is passed in disconnect api from APM
                                Log.e(TAG, "error disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                                transitionTo(mDisconnected);
                            }
                            transitionTo(mDisconnecting);
                        } else if (IsReconfigRequested) {
                            Log.w(TAG, "Reconfig requested Exclusive Access");
                            if (!mCapNativeInterface.ChangeCodecConfigPreference(mDevice, mReconfig)) { // this context Type is passed in disconnect api from APM
                                Log.e(TAG, "reconfig error " + mDevice);
                                break;
                            }
                        }
                    }
                } break;

                case CSIP_CONNECTION_STATE_CHANGED:
                    int state = (int)message.obj;
                    if (state == BluetoothProfile.STATE_DISCONNECTED)
                        mCsipConnectionState = BluetoothProfile.STATE_DISCONNECTED;
                    break;

                case CSIP_LOCK_RELEASE_TIMEOUT:
                    //lock release individual ?
                    Log.d(TAG, "Exclusive Access timeout to " + mDevice);
                    List<BluetoothDevice> devices = new ArrayList<BluetoothDevice>();
                    devices.add(mDevice);
                    mCapService.getCsipManager().setLock(mSetId, devices, mCapService.getCsipManager().UNLOCK);
                    mDeviceLocked = false;
                    break;

                case CSIP_LOCK_STATUS_RELEASED:
                    // ignore disconnect CSIP
                    removeMessages(CSIP_LOCK_RELEASE_TIMEOUT);
                    mDeviceLocked = false;
                    break;

                case CODEC_CONFIG_CHANGED: {
                    IsReconfigRequested = true;
                    mReconfig = mCapService.getCapName();
                    Log.d(TAG, "Reconfig request came");
                    //int setId = (int)message.obj;
                    int st = mCapService.getCsipConnectionState(mDevice);
                    if ((mDeviceLocked && st == BluetoothProfile.STATE_CONNECTED)) {
                        Log.w(TAG, "Device access is already granted and DeviceGroup is in connected state");
                        if (!mCapNativeInterface.ChangeCodecConfigPreference(mDevice, mReconfig)) {
                            Log.e(TAG, "reconfig error " + mDevice);
                            break;
                        }
                        break;
                    }
                    //mSetId = mSetCoordinator.getRemoteDeviceSetId(mDevice, null /*CAP_UUID*/); //TODO: UUID what to set ?
                    List<BluetoothDevice> members = new ArrayList<BluetoothDevice>();
                    Iterator<BluetoothDevice> i = mCapService.getCsipManager().getSetMembers(mSetId).iterator();
                    if (i != null) {
                        while (i.hasNext()) {
                            BluetoothDevice device = i.next();
                            if (mCapService.getCsipConnectionState(device) == BluetoothProfile.STATE_CONNECTED) {
                                members.add(device);
                            }
                        }
                    }
                    mCapService.getCsipManager().setLock(mSetId, members, mCapService.getCsipManager().LOCK);
                } break;

                case STACK_EVENT:
                    CapStackEvent event = (CapStackEvent) message.obj;
                    log("Connected: stack event: " + event);
                    if (!mDevice.equals(event.device)) {
                        Log.wtf(TAG, "Device(" + mDevice + "): event mismatch: " + event);
                    }
                    switch (event.type) {
                        case CapStackEvent.EVENT_TYPE_CONNECTION_STATE_CHANGED:
                            processConnectionEvent(event.valueInt1, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_AUDIO_STATE_CHANGED:
                            processAudioStateEvent(event.valueInt1, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_CODEC_CONFIG_CHANGED:
                            processCodecConfigEvent(event.codecStatus, event.valueInt2);
                            break;
                        default:
                            Log.e(TAG, "Connected: ignoring stack event: " + event);
                            break;
                    }
                    break;
                default:
                    return NOT_HANDLED;
            }
            return HANDLED;
        }

        // in Connected state
        private void processConnectionEvent(int event, int contextType) {
            switch (event) {
                case CapStackEvent.CONNECTION_STATE_DISCONNECTED: {
                    Log.w(TAG, "Connecting device disconnected: " + mDevice);
                    transitionTo(mDisconnected);
                } break;

                case CapStackEvent.CONNECTION_STATE_CONNECTED: {
                    //TODO:sendMessageDelayed(CSIP_LOCK_RELEASE_TIMEOUT, sCsipLockReleaseTimeoutMs);
                    Log.w(TAG, "CAP CONNECTED event: " + mDevice);
                } break;

                case CapStackEvent.CONNECTION_STATE_CONNECTING: {
                    Log.w(TAG, "Ignore CAP CONNECTED event: " + mDevice);
                } break;

                case CapStackEvent.CONNECTION_STATE_DISCONNECTING: {
                    Log.w(TAG, "Connected device disconnecting: " + mDevice);
                    transitionTo(mDisconnecting);
                } break;

                default:
                    Log.e(TAG, "Connection State Device: " + mDevice + " bad event: " + event);
                    break;
            }
        }


        // in Connected state
        private void processAudioStateEvent(int state,  int contextType) {
            Log.i(TAG, "Connected: processAudioStateEvent: state: " + state + "mIsMusicPlaying: " + mIsMusicPlaying);
            switch (state) {
                case CapStackEvent.AUDIO_STATE_STARTED: {
                    transitionTo(mStreaming);
                } break;
                case CapStackEvent.AUDIO_STATE_REMOTE_SUSPEND:
                case CapStackEvent.AUDIO_STATE_STOPPED: {
                    StreamAudioService service = StreamAudioService.getStreamAudioService();
                    synchronized (this) {
                        if (contextType == CONTEXT_TYPE_MUSIC) {
                            if (mIsMusicPlaying) {
                                Log.i(TAG, "Connected: stopped playing: " + mDevice);
                                mIsMusicPlaying = false;
                                //mCapService.setMcpAudioState(BluetoothA2dp.STATE_PLAYING, mDevice); // To be checked
                                service.onStreamStateChange(mDevice, BluetoothA2dp.STATE_NOT_PLAYING, CONTEXT_TYPE_MUSIC);
                            }
                        }
                    }
                } break;
                default:
                    Log.e(TAG, "Audio State Device: " + mDevice + " bad state: " + state);
                    break;
            }
        }
    }


    @VisibleForTesting
    class Streaming extends State {
        @Override
        public void enter() {
            Message currentMessage = getCurrentMessage();
            Log.i(TAG, "Enter Streaming(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));

            if ((mMusicConnectionState == BluetoothProfile.STATE_CONNECTED)) {
                removeDeferredMessages(CONNECT);
            }
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            if (!mIsMusicPlaying) {
                Log.i(TAG, "start playing: " + mDevice);
                mIsMusicPlaying = true;
                //mCapService.setMcpAudioState(BluetoothA2dp.STATE_PLAYING, mDevice); // To be checked
                service.onStreamStateChange(mDevice, BluetoothA2dp.STATE_PLAYING, ApmConst.AudioFeatures.MEDIA_AUDIO);
                mCapService.updateLeaChannelMode(BluetoothA2dp.STATE_PLAYING, mDevice);
            }
        }

        @Override
        public void exit() {
            Message currentMessage = getCurrentMessage();
            log("Exit Streaming(" + mDevice + "): " + (currentMessage == null ? "null"
                    : messageWhatToString(currentMessage.what)));
            StreamAudioService service = StreamAudioService.getStreamAudioService();
            service.onStreamStateChange(mDevice, BluetoothA2dp.STATE_NOT_PLAYING, CONTEXT_TYPE_MUSIC);
            mIsMusicPlaying = false;
        }

        @Override
        public boolean processMessage(Message message) {
            log("Streaming process message(" + mDevice + "): " + messageWhatToString(message.what));

            switch (message.what) {
                case CONNECT: {
                    Log.w(TAG, "Streaming: CONNECT ignored: " + mDevice);
                } break;

                case DISCONNECT: {//disconnect request goes individual
                    IsDisconnectRequested = true;
                    mIsDeviceWhitelisted = false;
                    mContextTypeToDisconnect = (int)message.obj;
                    //check if disconnect is for individual context type
                    Log.i(TAG, "Disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                    if (!mCapNativeInterface.disconnectCap(mDevice, mContextTypeToDisconnect)) { // this context Type is passed in disconnect api from APM
                        Log.e(TAG, "error disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                        transitionTo(mDisconnected);
                        break;
                    }
                    transitionTo(mDisconnecting);
                    /*mSetId = mSetCoordinator.getRemoteDeviceSetId(mDevice, null); // TODO: UUID ?
                    List<BluetoothDevice> members = new ArrayList<BluetoothDevice>();
                    members.add(mDevice);
                    //setlockvalue takes device list
                    mCsipLockRequested = true;
                    mDeviceLocked = false;
                    mSetCoordinator.setLockValue(mCapService.mCsipAppId, mSetId, members, BluetoothCsip.LOCK);*/
                } break;

                case CSIP_LOCK_STATUS_LOCKED: {
                    mCsipLockRequested = false;
                    int value = (int)message.arg1;
                    int setId = (int)message.obj;
                    int st = mCapService.getCsipConnectionState(mDevice);
                    Log.d(TAG, "Exclusive Access state changed:" + value);
                    if (value == mCapService.getCsipManager().LOCK) {
                        mDeviceLocked = true;
                        if (IsDisconnectRequested) {
                            Log.i(TAG, "Disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                            if (!mCapNativeInterface.disconnectCap(mDevice, mContextTypeToDisconnect)) { // this context Type is passed in disconnect api from APM
                                Log.e(TAG, "error disconnecting " + contextTypeToString(mContextTypeToDisconnect) +  " from " + mDevice);
                                transitionTo(mDisconnected);
                            }
                            transitionTo(mDisconnecting);
                        } else if (IsReconfigRequested) {
                            Log.w(TAG, "Reconfig requested Exclusive Access");
                            if (!mCapNativeInterface.ChangeCodecConfigPreference(mDevice, mReconfig)) { // this context Type is passed in disconnect api from APM
                                Log.e(TAG, "reconfig error " + mDevice);
                                break;
                            }
                        }
                    }
                } break;

                case CSIP_CONNECTION_STATE_CHANGED:
                    int state = (int)message.obj;
                    if (state == BluetoothProfile.STATE_DISCONNECTED)
                        mCsipConnectionState = BluetoothProfile.STATE_DISCONNECTED;
                    break;

                case CSIP_LOCK_RELEASE_TIMEOUT:
                    //lock release individual ?
                    Log.d(TAG, "Exclusive Access timeout to " + mDevice);
                    List<BluetoothDevice> devices = new ArrayList<BluetoothDevice>();
                    devices.add(mDevice);
                    mCapService.getCsipManager().setLock(mSetId, devices, mCapService.getCsipManager().UNLOCK);
                    mDeviceLocked = false;
                    break;

                case CSIP_LOCK_STATUS_RELEASED:
                    // ignore disconnect CSIP
                    removeMessages(CSIP_LOCK_RELEASE_TIMEOUT);
                    mDeviceLocked = false;
                    break;

                case CODEC_CONFIG_CHANGED: {
                    IsReconfigRequested = true;
                    mReconfig = mCapService.getCapName();
                    Log.d(TAG, "Reconfig request came");
                    int setId = (int)message.obj;
                    int st = mCapService.getCsipConnectionState(mDevice);
                    if ((mDeviceLocked && st == BluetoothProfile.STATE_CONNECTED)) {
                        Log.w(TAG, "Device is already acquired and DeviceGroup is in connected state");
                        if (!mCapNativeInterface.ChangeCodecConfigPreference(mDevice, mReconfig)) {
                            Log.e(TAG, "reconfig error " + mDevice);
                            break;
                        }
                        break;
                    }
                    //mSetId = mSetCoordinator.getRemoteDeviceSetId(mDevice, null /*CAP_UUID*/); //TODO: UUID what to set ?
                    List<BluetoothDevice> members = new ArrayList<BluetoothDevice>();
                    Iterator<BluetoothDevice> i = mCapService.getCsipManager().getSetMembers(setId).iterator();
                    if (i != null) {
                        while (i.hasNext()) {
                            BluetoothDevice device = i.next();
                            if (mCapService.getCsipConnectionState(device) == BluetoothProfile.STATE_CONNECTED) {
                                members.add(device);
                            }
                        }
                    }
                    mCapService.getCsipManager().setLock(setId,
                                members, mCapService.getCsipManager().LOCK);
                } break;
                case STACK_EVENT:
                    CapStackEvent event = (CapStackEvent) message.obj;
                    log("Streaming: stack event: " + event);
                    if (!mDevice.equals(event.device)) {
                        Log.wtf(TAG, "Device(" + mDevice + "): event mismatch: " + event);
                    }
                    switch (event.type) {
                        case CapStackEvent.EVENT_TYPE_CONNECTION_STATE_CHANGED:
                            processConnectionEvent(event.valueInt1, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_AUDIO_STATE_CHANGED:
                            processAudioStateEvent(event.valueInt1, event.valueInt2);
                            break;
                        case CapStackEvent.EVENT_TYPE_CODEC_CONFIG_CHANGED:
                            processCodecConfigEvent(event.codecStatus, event.valueInt2);
                            break;
                        default:
                            Log.e(TAG, "Streaming: ignoring stack event: " + event);
                            break;
                    }
                    break;
                    default:
                        return NOT_HANDLED;
            }
            return HANDLED;
        }

        // in Streaming state
        private void processConnectionEvent(int event, int contextType) {
            switch (event) {
                case CapStackEvent.CONNECTION_STATE_DISCONNECTED: {
                    //TODO: sendMessageDelayed(CSIP_LOCK_RELEASE_TIMEOUT, sCsipLockReleaseTimeoutMs);
                    Log.w(TAG, "Streaming device disconnected: " + mDevice);
                    transitionTo(mDisconnected);
                } break;

                case CapStackEvent.CONNECTION_STATE_CONNECTED: {
                    //TODO: sendMessageDelayed(CSIP_LOCK_RELEASE_TIMEOUT, sCsipLockReleaseTimeoutMs);
                    Log.w(TAG, "Ignored CAP CONNECTED event: " + mDevice);
                } break;

                case CapStackEvent.CONNECTION_STATE_CONNECTING: {
                    Log.w(TAG, "CAP CONNECTING event: " + mDevice);
                } break;

                case CapStackEvent.CONNECTION_STATE_DISCONNECTING: {
                    Log.w(TAG, "Streaming device disconnecting: " + mDevice);
                    transitionTo(mDisconnecting);
                } break;

                default:
                    Log.e(TAG, "Connection State Device: " + mDevice + " bad event: " + event);
                    break;
            }
        }

        // in Streaming state
        private void processAudioStateEvent(int state,  int contextType) {
            Log.i(TAG, "Streaming: processAudioStateEvent: state: " + state + "mIsMusicPlaying: " + mIsMusicPlaying);
            switch (state) {
                case CapStackEvent.AUDIO_STATE_STARTED:
                    Log.i(TAG, "Streaming: already started: " + mDevice);
                    break;
                case CapStackEvent.AUDIO_STATE_REMOTE_SUSPEND:
                case CapStackEvent.AUDIO_STATE_STOPPED:
                    synchronized (this) {
                        StreamAudioService service = StreamAudioService.getStreamAudioService();
                        if (contextType == CONTEXT_TYPE_MUSIC) {
                            if (mIsMusicPlaying) {
                                Log.i(TAG, "Streaming: stopped playing: " + mDevice);
                                mIsMusicPlaying = false;
                                //mCapService.setMcpAudioState(BluetoothA2dp.STATE_PLAYING, mDevice); // To be checked
                                service.onStreamStateChange(mDevice, BluetoothA2dp.STATE_NOT_PLAYING, CONTEXT_TYPE_MUSIC);
                                transitionTo(mConnected);
                            }
                        }
                    }
                    break;
                default:
                    Log.e(TAG, "Audio State Device: " + mDevice + " bad state: " + state);
                    break;
            }
        }
    }

    int getConnectionState() {
        return mMusicConnectionState;
    }

    int getCsipConnectionState() {
        return mCsipConnectionState;
    }

    BluetoothDevice getDevice() {
        return mDevice;
    }

    BluetoothDevice getPeerDevice() {
        BluetoothDevice d = null;
        List<BluetoothDevice> members = mCapService.getCsipManager().getSetMembers(mSetId);
        if (members == null) {
            Log.d(TAG, "No set member found");
            return d;
        }
        Iterator<BluetoothDevice> i = members.iterator();
        if (i != null) {
            while (i.hasNext()) {
                d = i.next();
                if (!(Objects.equals(d, mDevice))) {
                    Log.d(TAG, "Device: " + d);
                    break;
                }
            }
        }
        return d;
    }

    void removeDevicefromBgWL() {
        Log.d(TAG, "remove device from BG WL");
        if (mBluetoothGatt != null && mIsDeviceWhitelisted) {
            mIsDeviceWhitelisted = false;
            mBluetoothGatt.disconnect();
        }
    }

    boolean isConnected() {
        synchronized (this) {
            return (getConnectionState() == BluetoothProfile.STATE_CONNECTED);
        }
    }

    boolean isCsipLockRequested() {
        synchronized (this) {
            return mCsipLockRequested;
        }
    }

    boolean isMusicPlaying() {
        synchronized (this) {
            return mIsMusicPlaying;
        }
    }

    BluetoothCodecStatus getCodecStatus() {
        synchronized (this) {
            return mCodecStatus;
        }
    }

    // NOTE: This event is processed in any state
    @VisibleForTesting
    void processCodecConfigEvent(BluetoothCodecStatus newCodecStatus, int contextType) {
        Log.d(TAG,"ProcessCodecConfigEvent: context type :" + contextType);
        StreamAudioService service = StreamAudioService.getStreamAudioService();
        service.onMediaCodecConfigChange(mGroupAddress, newCodecStatus, contextType);
    }

    @Override
    protected String getLogRecString(Message msg) {
        StringBuilder builder = new StringBuilder();
        builder.append(messageWhatToString(msg.what));
        builder.append(": ");
        builder.append("arg1=")
                .append(msg.arg1)
                .append(", arg2=")
                .append(msg.arg2)
                .append(", obj=")
                .append(msg.obj);
        return builder.toString();
    }

    private static boolean sameSelectableCodec(BluetoothCodecStatus prevCodecStatus,
            BluetoothCodecStatus newCodecStatus) {
        if (prevCodecStatus == null) {
            return false;
        }
        return BluetoothCodecStatus.sameCapabilities(
                prevCodecStatus.getCodecsSelectableCapabilities(),
                newCodecStatus.getCodecsSelectableCapabilities());
    }

    private static String messageWhatToString(int what) {
        switch (what) {
            case CONNECT:
                return "CONNECT";
            case DISCONNECT:
                return "DISCONNECT";
            case STACK_EVENT:
                return "STACK_EVENT";
            case CONNECT_TIMEOUT:
                return "CONNECT_TIMEOUT";
            default:
                break;
        }
        return Integer.toString(what);
    }

    private static String contextTypeToString(int contextType) {
        switch (contextType) {
            case CONTEXT_TYPE_UNKNOWN:
                return "UNKNOWN";
            case CONTEXT_TYPE_MUSIC:
                return "MUSIC";
            default:
                break;
        }
        return Integer.toString(contextType);
    }

    private static String profileStateToString(int state) {
        switch (state) {
            case BluetoothProfile.STATE_DISCONNECTED:
                return "DISCONNECTED";
            case BluetoothProfile.STATE_CONNECTING:
                return "CONNECTING";
            case BluetoothProfile.STATE_CONNECTED:
                return "CONNECTED";
            case BluetoothProfile.STATE_DISCONNECTING:
                return "DISCONNECTING";
            default:
                break;
        }
        return Integer.toString(state);
    }

    /*private static String musicAudioStateToString(int state) {
        switch (state) {
            case BluetoothA2dp.STATE_PLAYING:
                return "PLAYING";
            case BluetoothA2dp.STATE_NOT_PLAYING:
                return "NOT_PLAYING";
            default:
                break;
        }
        return Integer.toString(state);
    }*/

    private static String voiceAudioStateToString(int state) {
        switch (state) {
          case BluetoothHeadset.STATE_AUDIO_DISCONNECTED:
            return "AUDIO_DISCONNECTED";
          case BluetoothHeadset.STATE_AUDIO_CONNECTING:
            return "AUDIO_CONNECTING";
          case BluetoothHeadset.STATE_AUDIO_CONNECTED:
            return "AUDIO_CONNECTED";
          case BluetoothHeadset.STATE_AUDIO_DISCONNECTING:
            return "AUDIO_DISCONNECTING";
          default:
            break;
        }
        return Integer.toString(state);
    }

    private static int CapStateToBluetoothProfileState(IState state) {
        if (state instanceof Disconnected) {
            return BluetoothProfile.STATE_DISCONNECTED;
        } else if (state instanceof Connecting) {
            return BluetoothProfile.STATE_CONNECTING;
        } else if (state instanceof Connected) {
            return BluetoothProfile.STATE_CONNECTED;
        } else if (state instanceof Disconnecting) {
            return BluetoothProfile.STATE_DISCONNECTING;
        }
        Log.w(TAG, "Unknown State");
        return BluetoothProfile.STATE_DISCONNECTED;
    }

    public void dump(StringBuilder sb) {
        ProfileService.println(sb, "mDevice: " + mDevice);
        ProfileService.println(sb, "  StateMachine: " + this.toString());
        ProfileService.println(sb, "  mIsMusicPlaying: " + mIsMusicPlaying);
        synchronized (this) {
            if (mCodecStatus != null) {
                ProfileService.println(sb, "  mCodecConfig: " + mCodecStatus.getCodecConfig());
            }
        }
        // Dump the state machine logs
        StringWriter stringWriter = new StringWriter();
        PrintWriter printWriter = new PrintWriter(stringWriter);
        super.dump(new FileDescriptor(), printWriter, new String[]{});
        printWriter.flush();
        stringWriter.flush();
        ProfileService.println(sb, "  StateMachineLog:");
        Scanner scanner = new Scanner(stringWriter.toString());
        while (scanner.hasNextLine()) {
            String line = scanner.nextLine();
            ProfileService.println(sb, "    " + line);
        }
        scanner.close();
    }

    @Override
    protected void log(String msg) {
        if (DBG) {
            super.log(msg);
        }
    }
}
