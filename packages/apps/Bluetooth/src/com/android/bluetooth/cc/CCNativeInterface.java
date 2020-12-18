/*
 *Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 *Not a contribution
 */

/*
 * Copyright 2017 The Android Open Source Project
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

/*
 * Defines the native interface that is used by state machine/service to
 * send or receive messages from the native stack. This file is registered
 * for the native methods in the corresponding JNI C++ file.
 */
package com.android.bluetooth.cc;

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.util.Log;

import com.android.bluetooth.Utils;
import com.android.internal.annotations.GuardedBy;
import com.android.internal.annotations.VisibleForTesting;

/**
 * Ccp Native Interface to/from JNI.
 */
public class CCNativeInterface {
    private static final String TAG = "CCNativeInterface";
    private static final boolean DBG = true;
    private BluetoothAdapter mAdapter;

    @GuardedBy("INSTANCE_LOCK")
    private static CCNativeInterface sInstance;
    private static final Object INSTANCE_LOCK = new Object();

    static {
        classInitNative();
    }

    private CCNativeInterface() {
        mAdapter = BluetoothAdapter.getDefaultAdapter();
        if (mAdapter == null) {
            Log.w(TAG, "No Bluetooth Adapter Available");
        }
    }

     /**
     * This class is a singleton because native library should only be loaded once
     *
     * @return default instance
     */
    public static CCNativeInterface getInstance() {
        synchronized (INSTANCE_LOCK) {
            if (sInstance == null) {
                sInstance = new CCNativeInterface();
            }
            return sInstance;
        }
    }

    /**
     * Initialize native stack
     *
     * @param ccsClients maximum number of CCS clients that can be connected simultaneously
     * @param inbandRingingEnabled whether in-band ringing is enabled on this AG
     */
    @VisibleForTesting
    public void init(int ccsClients, boolean inbandRingingEnabled) {
        initializeNative("00008fd1-0000-1000-8000-00805F9B34FB", ccsClients, inbandRingingEnabled);
    }

    /**
     * Cleanup the native interface.
     */
    @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public void cleanup() {
        cleanupNative();
    }

    /**
     * Disconnects Call control from a remote device.
     *
     * @param device the remote device
     * @return true on success, otherwise false.
     */
    @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean disconnect(BluetoothDevice device) {
        return disconnectNative(getByteAddress(device));
    }
    /**
     * update CC optional supported feature
     * @param feature
     */
  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean CallControlOptionalFeatures(int feature) {
        return callControlPointOpcodeSupportedNative(feature);
    }

  /**
     * Sets the Ccp call state
     * @param state
     */
  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean CallState(int index, int state, int flags) {
        return callStateNative(index, state, flags);
    }

  /**
     * update CC Bearer name
     * @param Bearer name
     */
  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean BearerProviderName(String name, BluetoothDevice device) {
        return updateBearerNameNative(name);
    }

    /**
     * update CC Bearer  technology type
     * @param Bearer technology
     */
  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean BearerProviderTechnology(int tech_type, BluetoothDevice device) {
         return updateBearerTechnologyNative(tech_type);

    }

  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean UpdateStatusFlags(int value) {
        return UpdateStatusFlagsNative(value);
    }
  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean UpdateSignalStrength(int signal_value) {
        return updateSignalStatusNative(signal_value);
    }


  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
   public boolean updateSupportedBearerList(String supportedBearers) {
      return  updateSupportedBearerListNative(supportedBearers);
   }

  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean callControlResponse(int op, int index, int status) {
        return callControlResponseNative(op, index, status);
    }

  /**
     * update active device
     * @param device
       * @param setId
     */
  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean setActiveDevice(BluetoothDevice device, int setId) {
        return setActiveDeviceNative(setId, getByteAddress(device));
    }
    /**
     * Sets call content control id
     * @param ccid
     */
  @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean contentControlId(int ccid) {

        return contentControlIdNative(ccid);
    }

    private BluetoothDevice getDevice(byte[] address) {
        return mAdapter.getRemoteDevice(address);
    }

    private byte[] getByteAddress(BluetoothDevice device) {
        if (device == null) {
            return Utils.getBytesFromAddress("00:00:00:00:00:00");
        }
        return Utils.getBytesFromAddress(device.getAddress());
    }

    // Callbacks from the native stack back into the Java framework.
    // All callbacks are routed via the Service which will disambiguate which
    private void OnConnectionStateChanged(int state, byte[] address) {
        if (DBG) {
            Log.d(TAG, "OnConnectionStateChanged: " + state);
        }
        BluetoothDevice device = getDevice(address);

        CCService service = CCService.getCCService();
        if (service != null)
            service.onConnectionStateChanged(device, state);
    }

    private void CallControlPointChangedRequest(int op, int call_index, String dialNumber, byte[] address) {
        BluetoothDevice device = getDevice(address);
        if (DBG) {
            Log.d(TAG, "CallControlPointChangedRequest: " +op);
        }
        CCService service = CCService.getCCService();
        if (service != null)
            service.onCallControlPointChangedRequest(op,call_index, dialNumber, device);
    }

    // Native methods that call into the JNI interface
    private static native void classInitNative();
    private native void initializeNative(String uuid, int max_ccs_clients, boolean inbandRingingEnabled);
    private native void cleanupNative();
    private native boolean callControlPointOpcodeSupportedNative(int feature);
    private native boolean callStateNative(int index, int state, int flags);
    private native boolean updateBearerNameNative(String providerName);
    private native boolean updateBearerTechnologyNative(int tech_type);
    private native boolean updateSignalStatusNative(int signal);
    private native boolean UpdateStatusFlagsNative(int value);
    private native boolean setActiveDeviceNative(int setId, byte[] address);
    private native boolean contentControlIdNative(int ccid);
    private native boolean disconnectNative(byte[] address);
    private native boolean callControlResponseNative(int op, int index, int status);
    private native boolean updateSupportedBearerListNative(String supportedBearers);
}
