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

package android.bluetooth;

import android.Manifest;
import android.annotation.Nullable;
import android.annotation.RequiresPermission;
import android.annotation.SdkConstant;
import android.annotation.SdkConstant.SdkConstantType;
//import android.annotation.UnsupportedAppUsage;
import android.content.Context;
import android.os.Binder;
import android.os.Build;
import android.os.IBinder;
import android.os.ParcelUuid;
import android.os.RemoteException;
import android.util.Log;
import android.app.ActivityThread;
import java.util.ArrayList;
import java.util.List;

/**
 * This class provides the public APIs to control the Bluetooth A2DP
 * profile.
 *
 * <p>BluetoothA2dp is a proxy object for controlling the Bluetooth A2DP
 * Service via IPC. Use {@link BluetoothAdapter#getProfileProxy} to get
 * the BluetoothA2dp proxy object.
 *
 * <p> Android only supports one connected Bluetooth A2dp device at a time.
 * Each method is protected with its appropriate permission.
 * @hide
 */

public final class BluetoothBapBroadcast implements BluetoothProfile{
    private static final String TAG = "BluetoothBapBroadcast";
    private static final boolean DBG = true;
    private static final boolean VDBG = false;

    /**
     * Intent used to broadcast the change in BAP broadcast state.
     *
     * <p>This intent will have 3 extras:
     * <ul>
     * <li> {@link #EXTRA_STATE} - The current state of the profile. </li>
     * <li> {@link #EXTRA_PREVIOUS_STATE}- The previous state of the profile.</li>
     * </ul>
     *
     * <p>{@link #EXTRA_STATE} or {@link #EXTRA_PREVIOUS_STATE} can be any of
     * {@link #STATE_Disabled}, {@link #Enabling},
     * {@link #STATE_ENABLED}, {@link #STATE_DISABLING}.
     *
     * <p>Requires {@link android.Manifest.permission#BLUETOOTH} permission to
     * receive.
     * @hide
     */
    @SdkConstant(SdkConstantType.BROADCAST_INTENT_ACTION)
    public static final String ACTION_BAP_BROADCAST_STATE_CHANGED =
            "android.bluetooth.bap.profile.action.BROADCAST_STATE_CHANGED";

    /**
     * Intent used to broadcast the change in BAP broadcast audio state.
     *
     * <p>This intent will have 3 extras:
     * <ul>
     * <li> {@link #EXTRA_STATE} - The current audio state . </li>
     * <li> {@link #EXTRA_PREVIOUS_STATE}- The previous audio state.</li>
     * </ul>
     *
     * <p>{@link #EXTRA_STATE} or {@link #EXTRA_PREVIOUS_STATE} can be any of
     * {@link #STATE_PLAYING}, {@link #STATE_NOT_PLAYING},
     *
     * <p>Requires {@link android.Manifest.permission#BLUETOOTH} permission to
     * receive.
     * @hide
     */
    @SdkConstant(SdkConstantType.BROADCAST_INTENT_ACTION)
    public static final String ACTION_BAP_BROADCAST_AUDIO_STATE_CHANGED =
            "android.bluetooth.bap.profile.action.BROADCAST_AUDIO_STATE_CHANGED";

    /**
     * Intent used to broadcast encryption key generation status.
     *
     * <p>This intent will have 2 extras:
     * <ul>
     * <li> {@link #EXTRA_STATE} - The current audio state . </li>
     * </ul>
     *
     * <p>{@link #EXTRA_STATE} can be any of
     * {@link #TRUE}, {@link #FALSE},
     *
     * <p>Requires {@link android.Manifest.permission#BLUETOOTH} permission to
     * receive.
     * @hide
     */
    @SdkConstant(SdkConstantType.BROADCAST_INTENT_ACTION)
    public static final String ACTION_BAP_BROADCAST_ENCRYPTION_KEY_GENERATED =
            "android.bluetooth.bap.profile.action.BROADCAST_ENCRYPTION_KEY_GENERATED";

    public static final int STATE_DISABLED = 10;
    public static final int STATE_ENABLING = 11;
    public static final int STATE_ENABLED = 12;
    public static final int STATE_DISABLING = 13;
    public static final int STATE_STREAMING = 14;
    public static final int STATE_PLAYING = 10;
    public static final int STATE_NOT_PLAYING = 11;

    private BluetoothAdapter mAdapter;
    private final BluetoothProfileConnector<IBluetoothBapBroadcast> mProfileConnector =
            new BluetoothProfileConnector(this, BluetoothProfile.BAP_BROADCAST, "BluetoothBapBroadcast",
                    IBluetoothBapBroadcast.class.getName()) {
                @Override
                public IBluetoothBapBroadcast getServiceInterface(IBinder service) {
                    return IBluetoothBapBroadcast.Stub.asInterface(Binder.allowBlocking(service));
                }
    };
    /**
     * Create a BluetoothBap proxy object for interacting with the local
     * Bluetooth BAP service.
     * @hide
     */
    /*package*/ BluetoothBapBroadcast(Context context, ServiceListener listener) {
        mAdapter = BluetoothAdapter.getDefaultAdapter();
        mProfileConnector.connect(context, listener);
    }

    /*
     * @hide
    */
    //@UnsupportedAppUsage
    /*package*/ void close() {
        mProfileConnector.disconnect();
    }

    /*
     * @hide
    */
    private IBluetoothBapBroadcast getService() {
        return mProfileConnector.getService();
    }

    @Override
    public void finalize() {
        // The empty finalize needs to be kept or the
        // cts signature tests would fail.
    }
    /*
     * @hide
    */
    //@UnsupportedAppUsage
    public boolean SetBapBroadcastMode(boolean enable) {
        if (DBG) log("EnableBapBroadcast");
        String packageName = ActivityThread.currentPackageName();
        try {
            final IBluetoothBapBroadcast service = getService();
            if (service != null && isEnabled()) {
                return service.SetBapBroadcast(enable, packageName);
            }
            if (service == null) Log.w(TAG, "Proxy not attached to service");
            return false;
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
            return false;
        }
    }
    /**
     * Not supported - please use {@link BluetoothManager#getConnectedDevices(int)}
     * with {@link BluetoothProfile#GATT} as argument
     *
     * @throws UnsupportedOperationException
     */
    @Override
    public int getConnectionState(BluetoothDevice device) {
        throw new UnsupportedOperationException(
                   "Use BluetoothManager#getConnectedDevices instead.");
    }
    /**
     * Not supported - please use {@link BluetoothManager#getConnectedDevices(int)}
     * with {@link BluetoothProfile#GATT} as argument
     *
     * @throws UnsupportedOperationException
     */
    @Override
    public List<BluetoothDevice> getDevicesMatchingConnectionStates(int[] states) {
        throw new UnsupportedOperationException(
                   "Use BluetoothManager#getConnectedDevices instead.");
    }
    /**
     * Not supported - please use {@link BluetoothManager#getConnectedDevices(int)}
     * with {@link BluetoothProfile#GATT} as argument
     *
     * @throws UnsupportedOperationException
     */
    @Override
    public List<BluetoothDevice> getConnectedDevices() {
        throw new UnsupportedOperationException(
                   "Use BluetoothManager#getConnectedDevices instead.");
    }

    /*
     * @hide
    */
    public boolean SetEncryption(boolean enable, int enc_len/*4bytes,16bytes*/, boolean use_existing) {
        if (DBG) log("SetEncryption");
        String packageName = ActivityThread.currentPackageName();
        try {
            final IBluetoothBapBroadcast service = getService();
            if (service != null && isEnabled()) {
                return service.SetEncryption(enable, enc_len, use_existing, packageName);
            }
            if (service == null) Log.w(TAG, "Proxy not attached to service");
            return false;
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
            return false;
        }
    }
    /*
     * @hide
    */
    public byte[] GetEncryptionKey() {
        if (DBG) log("GetBroadcastEncryptionKey");
        String packageName = ActivityThread.currentPackageName();
        try {
            final IBluetoothBapBroadcast service = getService();
            if (service != null && isEnabled()) {
                return service.GetEncryptionKey(packageName);
            }
            if (service == null) Log.w(TAG, "Proxy not attached to service");
            return null;
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
            return null;
        }
    }
    /*
     * @hide
    */
    public int GetBapBroadcastStatus() {
        if (DBG) log("GetBapBroadcastStatus");
        String packageName = ActivityThread.currentPackageName();
        try {
            final IBluetoothBapBroadcast service = getService();
            if (service != null && isEnabled()) {
                return service.GetBapBroadcastStatus(packageName);
            }
            if (service == null) Log.w(TAG, "Proxy not attached to service");
            return STATE_DISABLED;
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
            return STATE_DISABLED;
        }
    }
    //@UnsupportedAppUsage
//    public @Nullable BluetoothCodecStatus getCodecStatus(BluetoothDevice device) {return null;}

    private boolean isEnabled() {
        if (mAdapter.getState() == BluetoothAdapter.STATE_ON) return true;
        return false;
    }

    private static void log(String msg) {
        Log.d(TAG, msg);
    }
}


