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

package android.bluetooth;

import android.annotation.SdkConstant;
import android.annotation.SdkConstant.SdkConstantType;
import android.bluetooth.IBluetoothCsipCallbacks;
import android.content.Context;
import android.os.Binder;
import android.os.Handler;
import android.os.IBinder;
import android.os.ParcelUuid;
import android.os.RemoteException;
import android.util.Log;

import java.util.ArrayList;
import java.util.List;
import java.util.UUID;


/**
 * This class provides the public APIs to perform operations of
 * the Coordinated Set Identification Profile.
 *
 * <p> This class provides Bluetooth CSIP Profile functionalities to enable
 * communication with remote devices which are grouped together to achieve
 * common use cases in coordinated manner.
 * <p> BluetoothCsip is a proxy object for controlling the Bluetooth CSIP
 * Service via IPC. Use BluetoothAdapter#getProfileProxy to get the BluetoothCsip
 * proxy object. Use BluetoothAdapter#closeProfileProxy to close connection
 * of the BluetoothCsip proxy object with the profile service.
 * <p> BluetoothCsip proxy object can be used to identify and fetch coordinated set.
 * Also, API’s are exposed to get exclusive access of set members for critical
 * operations. Implement BluetoothCsipCallbacks to get results invoked API's.
 *
 * @hide
 */


public final class BluetoothCsip implements BluetoothProfile {
    private static final String TAG = "BluetoothCsip";
    private static final boolean DBG = true;
    private static final boolean VDBG = false;

    /** CSIP App is registerd for callbacks successfully */
    public static final int APP_REGISTRATION_SUCCESSFUL = 0;
    /** CSIP App registration failed for callbacks */
    public static final int APP_REGISTRATION_FAILED = 1;

    /** Coordinated Set Discovery Status when discovery is started */
    public static final int SET_DISCOVERY_STARTED = 0x00;

    /** Coordinated Set Discovery Status when discovery is stopped */
    public static final int SET_DISCOVERY_STOPPED = 0x01;

    /** When Application starts coordinated set discovery */
    public static final int DISCOVERY_STARTED_BY_APPL = 0x00;

    /** When Application stops coordinated set discovery */
    public static final int DISCOVERY_STOPPED_BY_APPL = 0x01;

    /** When coordinated set discovery is started as a result of
     * change in coordinated set property. */
    public static final int DISCOVERY_STARTED_SET_PROP_CHANGED = 0x02;

    /** When all set members of coordinated set are discovered */
    public static final int DISCOVERY_COMPLETED = 0x03;

    /** Coordinated set discovery by timeeut. Set member not found in 10 sec. */
    public static final int DISCOVERY_STOPPED_BY_TIMEOUT = 0x04;

    /** Invalid params are provided for set discovery */
    public static final int DISCOVERY_NOT_STARTED_INVALID_PARAMS = 0x05;

    /** UNLOCK Value */
    public static final int UNLOCK = 0x01;

    /** LOCK Value */
    public static final int LOCK = 0x02;

    /* Changed Lock Status when lock request or release procedure is called */
    /** When lock value is changed to #UNLOCK for all reqested set members */
    public static final int ALL_LOCKS_RELEASED = 0x00;

    /** When lock value of set member is changed to #UNLOCK by timeout */
    public static final int LOCK_RELEASED_BY_TIMEOUT = 0x01;

    /** When lock value of all requested set members is changed to #LOCK */
    public static final int ALL_LOCKS_ACQUIRED = 0x02;

    /** When lock value of some of the requested set members is changed to #LOCK
      * because of timeout in lock operation */
    public static final int SOME_LOCKS_ACQUIRED_REASON_TIMEOUT = 0x03;

    /** When lock value of some of the requested set members is changed to #LOCK
      * because some of the set members were disconnected */
    public static final int SOME_LOCKS_ACQUIRED_REASON_DISCONNECTION = 0x04;

    /** When Lock operation fails as one of the set members denied to set value to #LOCK*/
    public static final int LOCK_DENIED = 0x05;

    /** Suggests that invalid parameters are passed in #setLockValue request*/
    public static final int INVALID_LOCK_REQ_PARAMS = 0x06;

    /** Invalid Coordinated Set ID */
    public static final int INVALID_SET_ID = 0x10;

    /** MIN SET_ID Value*/
    public static final int SET_ID_MIN = 0x00;
    /** MAX SET_ID Value*/
    public static final int SET_ID_MAX = 0x0F;

    /** Invalid APP ID */
    public static final int INVALID_APP_ID = 0x10;

    /** MIN APP_ID Value*/
    public static final int APP_ID_MIN = 0x00;
    /** MAX APP_ID Value*/
    public static final int APP_ID_MAX = 0x0F;

    public static final String ACTION_CONNECTION_STATE_CHANGED =
                "android.bluetooth.csip.profile.action.CONNECTION_STATE_CHANGED";

    private int mAppId;
    private boolean mAppRegistered = false;
    private Handler mHandler;
    private BluetoothCsipCallbacks mCallbacks;

    private BluetoothAdapter mAdapter;
    private final BluetoothProfileConnector<IBluetoothCsip> mProfileConnector =
        new BluetoothProfileConnector(this, BluetoothProfile.CSIP_CLIENT,
                "BluetoothCsip", IBluetoothCsip.class.getName()) {
            @Override
            public IBluetoothCsip getServiceInterface(IBinder service) {
                return IBluetoothCsip.Stub.asInterface(Binder.allowBlocking(service));
            }
        };

    /**
     * Creates a BluetoothCsip proxy object for interacting with the local
     * Bluetooth Service which handles coordinated set operations.
     * @hide
     */
    /*package*/ BluetoothCsip(Context context, ServiceListener listener) {
        mAdapter = BluetoothAdapter.getDefaultAdapter();
        mProfileConnector.connect(context, listener);
        IBluetoothManager mgr = mAdapter.getBluetoothManager();
        if (mgr != null) {
            try {
                mgr.registerStateChangeCallback(mBluetoothStateChangeCallback);
            } catch (RemoteException re) {
                Log.e(TAG, "", re);
            }
        }
    }

    private final IBluetoothStateChangeCallback mBluetoothStateChangeCallback =
               new IBluetoothStateChangeCallback.Stub() {
                   public void onBluetoothStateChange(boolean up) {
                       if (!up) {
                           mAppRegistered = false;
                       }
                   }
               };

    /**
     * Close this Bluetooth CSIP client object.
     *
     * Application should call this method as soon as it is done with
     * CSIP client operations.
     */
    /*package*/ void close() {
        if (VDBG) log("close()");

        mAppRegistered = false;
        final IBluetoothCsip service = getService();
        if (service != null) {
            try {
                service.unregisterCsipApp(mAppId);
            } catch (RemoteException e) {
                Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
            }
        }

        mProfileConnector.disconnect();
    }

    /**
     * @hide
     */
    private IBluetoothCsip getService() {
        return mProfileConnector.getService();
    }

    /**
     * {@inheritDoc}
     */
    @Override
    public void finalize() {
        close();
    }

    /**
     * {@inheritDoc}
     */
    @Override
    public List<BluetoothDevice> getConnectedDevices() {
        if (VDBG) log("getConnectedDevices()");

        return null;
    }

    /**
     * {@inheritDoc}
     */
    @Override
    public List<BluetoothDevice> getDevicesMatchingConnectionStates(int[] states) {
        if (VDBG) log("getDevicesMatchingStates()");

        return null;
    }

    private boolean isEnabled() {
        return mAdapter.getState() == BluetoothAdapter.STATE_ON;
    }

    private static boolean isValidDevice(BluetoothDevice device) {
        return device != null &&
                BluetoothAdapter.checkBluetoothAddress(device.getAddress());
    }

    /**
     * {@inheritDoc}
     */
    @Override
    public int getConnectionState(BluetoothDevice device) {
        if (VDBG) log("getState(" + device + ")");
        return BluetoothProfile.STATE_DISCONNECTED;
    }

    private final IBluetoothCsipCallbacks.Stub mBluetoothCsipCallback =
            new IBluetoothCsipCallbacks.Stub() {

        @Override
        public void onCsipAppRegistered(int status, int appId) {
            if (DBG) {
                Log.d(TAG, "onCsipAppRegistered() - status=" + status
                        + " appId = " + appId);
            }

            if (status != APP_REGISTRATION_SUCCESSFUL) {
              mAppRegistered = false;
            }

            mAppId = appId;
            runOrQueueCallback(new Runnable() {
                @Override
                public void run() {
                    final BluetoothCsipCallbacks callback = mCallbacks;
                    if (callback != null) {
                        callback.onCsipAppRegistered(status, appId);
                    }
                }
            });
        }

        @Override
        public void onCsipAppUnregistered(int status) {
            if (DBG) {
                Log.d(TAG, "onCsipAppUnregistered() - status=" + status
                        + " mAppId=" + mAppId);
            }
        }

        @Override
        public void onConnectionStateChanged (int state, BluetoothDevice device) {
            if (DBG) {
                Log.d(TAG, "onConnectionStateChanged() - state = " + state
                        + " device = " + device);
            }

            runOrQueueCallback(new Runnable() {
                @Override
                public void run() {
                    final BluetoothCsipCallbacks callback = mCallbacks;
                    if (callback != null) {
                        callback.onConnectionStateChanged(state, device);
                    }
                }
            });
        }

        @Override
        public void onNewSetFound(int setId, BluetoothDevice device,
                ParcelUuid uuid) {
            if (DBG) {
                Log.d(TAG, "onNewSetFound() - appId = " + mAppId +
                        ", setId = " + setId + ", device: " + device +
                        ", Including service UUID: " + uuid.toString());
            }

            runOrQueueCallback(new Runnable() {
                @Override
                public void run() {
                    final BluetoothCsipCallbacks callback = mCallbacks;
                    if (callback != null) {
                        callback.onNewSetFound(setId, device, uuid.getUuid());
                    }
                }
            });
        }

        @Override
        public void onSetDiscoveryStatusChanged(int setId, int status, int reason) {
            if (DBG) {
                Log.d(TAG, "onSetDiscoveryStatusChanged() - appId = " + mAppId +
                        ", setId = " + setId + ", status: " + status +
                        ", reason: " + reason);
            }

            runOrQueueCallback(new Runnable() {
                @Override
                public void run() {
                    final BluetoothCsipCallbacks callback = mCallbacks;
                    if (callback != null) {
                        callback.onSetDiscoveryStatusChanged(setId, status, reason);
                    }
                }
            });
        }

        @Override
        public void onSetMemberFound(int setId, BluetoothDevice device) {
            if (DBG) {
                Log.d(TAG, "onSetMemberFound() - appId = " + mAppId + ", device = " + device);
            }

            runOrQueueCallback(new Runnable() {
                @Override
                public void run() {
                    final BluetoothCsipCallbacks callback = mCallbacks;
                    if (callback != null) {
                        callback.onSetMemberFound(setId, device);
                    }
                }
            });
        }

        @Override
        public void onLockStatusChanged(int setId, int value, int status,
                List<BluetoothDevice> devices) {
            if (DBG) {
                Log.d(TAG, "onLockStatusChanged() - appId = " + mAppId
                        + ", setId = " + setId + ", value = " + value
                        + " lockStatus = " + status + ", devices: " + devices);
            }

            runOrQueueCallback(new Runnable() {
                @Override
                public void run() {
                    final BluetoothCsipCallbacks callback = mCallbacks;
                    if (callback != null) {
                        callback.onLockStatusChanged(setId, value, status, devices);
                    }
                }
            });
        }

        @Override
        public void onLockStatusFetched(int setId, int lockStatus) {
            // for ordered access procedure
        }

        @Override
        public void onLockAvailable (int setId, BluetoothDevice device) {
            if (DBG) {
                Log.d(TAG, "onLockAvailable() - appId = " + mAppId + ", setId = " + setId
                        + ", device: " + device);
            }

            runOrQueueCallback(new Runnable() {
                @Override
                public void run() {
                    final BluetoothCsipCallbacks callback = mCallbacks;
                    if (callback != null) {
                        callback.onLockAvailable(setId, device);
                    }
                }
            });
        }
    };

    /**
     * Registers callbacks to be received by application on completion of
     * required operations.
     *
     * @param callbacks    Reference of BluetoothCsipCallbacks implemented in
     *                     application.
     * @param handler      handler that will receive asynchronous callbacks.
     * @return true, if operation was initiated successfully.
     */
    public boolean registerCsipApp(BluetoothCsipCallbacks callbacks, Handler handler) {
        if (DBG) log("registerCsipApp() mAppRegistered = " + mAppRegistered);

        /* Check if app is trying multiple registrations */
        if (mAppRegistered) {
            Log.e(TAG, "App already registered.");
            return false;
        }

        mAppRegistered = true;
        mHandler = handler;
        mCallbacks = callbacks;

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy not attached to CsipService. Can't register App.");
            return false;
        }

        try {
            UUID uuid = UUID.randomUUID();
            service.registerCsipApp(new ParcelUuid(uuid), mBluetoothCsipCallback);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return false;
     }

    /**
     * Starts discovery of the remaining set members which are part a given Set.
     *
     * <p> This API should be called when onNewSetFound() is received in the
     * application and when given set is the required coordinated set. This
     * API can also be used to rediscover the undiscovered set members.
     *
     * <p> To the application that started set discovery,
     * BluetoothCsipCallbacks#onSetMemberDiscovered callback will be given when
     * a new set member is found and BluetoothCsipCallbacks#onSetDiscoveryStatusChanged
     * callback will be given when discovery is started.
     *
     * @param setId    Identifier of the coordinated set for which set
     *                 discovery has to be started.
     * @return true, if operation was initiated successfully.
     */
    public boolean startSetDiscovery(int setId) {
        if (DBG) log("startSetDiscovery() : setId = " + setId);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return false;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't start Set Discovery");
            return false;
        }

        try {
            UUID uuid = UUID.randomUUID();
            service.startSetDiscovery(mAppId ,setId);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return true;
    }

    /**
     * Stops ongoing set discovery for coordinated set identified by setId.
     *
     * <p> BluetoothCsipCallbacks#onSetDiscoveryStatusChanged is given
     * when set discovery is stopped.
     *
     * @param setId    Identifier of the coordinated set for which set
     *                 discovery has to be stopped.
     * @return true, if operation was initiated successfully.
     */
    public boolean stopSetDiscovery(int setId) {
        if (DBG) log("stopSetDiscovery() : setId = " + setId);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return false;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't Stop Set Discovery");
            return false;
        }

        try {
            service.stopSetDiscovery(mAppId ,setId);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return true;
    }

    /**
     * Fetches already discovered coordinated sets.
     *
     * <p>To the application that started set discovery,
     * BluetoothCsipCallbacks#onSetMemberDiscovered callback will be given when
     * a new set member is found and BluetoothCsipCallbacks#onSetDiscoveryStatusChanged
     * callback will be given when discovery is started.
     *
     * @return    List of CoordinatedSet that are already discovered.
     */
    public List<CoordinatedSet> getDiscoveredCoordinatedSets() {
        return getDiscoveredCoordinatedSets(false);
    }

    /**
     * Fetches already discovered coordinated sets.
     *
     * To the application that started set discovery,
     * BluetoothCsipCallbacks#onSetMemberDiscovered callback will be given when
     * a new set member is found and BluetoothCsipCallbacks#onSetDiscoveryStatusChanged
     * callback will be given when discovery is started.
     *
     * @param mPublicAddr  All discovered CoordinatedSet with public address of set members.
     * @return    List of CoordinatedSet that are already discovered.
     * @hide
     */
    public List<CoordinatedSet> getDiscoveredCoordinatedSets(boolean mPublicAddr) {
        if (DBG) log("getDiscoveredCoordinatedSets()");

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return null;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't fetch coordinated Sets.");
            return null;
        }

        try {
            List<CoordinatedSet> cSets = service.getDiscoveredCoordinatedSets(mPublicAddr);
            return cSets;
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }

        return null;
    }

    /**
     * Fetch details of a already discovered coordinated set identified by setId.
     *
     * @param setId   Identifier of the coordinated Set for which set details are required.
     * @return        Required CoordinatedSet.
     */
    public CoordinatedSet getCoordinatedSet(int setId) {
        return getCoordinatedSet(setId, false);
    }

    /**
     * Fetch details of a already discovered coordinated set identified by setId.
     *
     * @param setId         Identifier of the coordinated Set for which set
     *                      details are required.
     * @param mPublicAddr   CoordinatedSet with Public Address if the set members
     * @return        Required CoordinatedSet.
     * @hide
     */
    public CoordinatedSet getCoordinatedSet(int setId, boolean mPublicAddr) {
        if (DBG) log("stopSetDiscovery() : setId = " + setId);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return null;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't fetch coordinated Set.");
            return null;
        }

        try {
            CoordinatedSet cSet = service.getCoordinatedSet(setId, mPublicAddr);
            return cSet;
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }

        return null;
    }

    /**
     * Get Set Identifier of the remote device to which it belongs.
     *
     * @param device        BluetoothDevice instance of the remote device.
     * @param uuid          ParcelUuid of the primary service in which this
     *                      Coordinated Service is included.
     * @return              Set identifier of the required set for the device
     */
    public int getRemoteDeviceSetId (BluetoothDevice device, ParcelUuid uuid) {
        return getRemoteDeviceSetId(device, uuid, false);
    }

    /**
     * Get Set Identifier of the remote device to which it belongs.
     *
     * @param device        BluetoothDevice instance of the remote device.
     * @param uuid          ParcelUuid of the primary service in which this
     *                      Coordinated Service is included.
     * @param mPublicAddr   Suggests that set identifier is required for passed
     *                      public address of the remote device.
     * @return              Set identifier of the required set for the device
     * @hide
     */
    public int getRemoteDeviceSetId (BluetoothDevice device, ParcelUuid uuid,
            boolean mPublicAddr) {
        if (DBG) log("getRemoteDeviceSetId() : device = " + device);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return INVALID_SET_ID;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService.Can't get set id for device.");
            return INVALID_SET_ID;
        }

        try {
            return service.getRemoteDeviceSetId(device, uuid, mPublicAddr);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return INVALID_SET_ID;
    }

    /**
     * Suggests whether discovery for a given coordinated set is ongoing.
     *
     * @param setId    Identifier of the coordinated Set for which discovery
     *                 status is to be known.
     * @return         true, if set discovery is ongoing for mentioned set.
     *                 Otherwise, false.
     */
    public boolean isSetDiscoveryInProgress (int setId) {
        if (DBG) log("isSetDiscoveryInProgress() : setId = " + setId);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return false;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService.Can't get discovery status.");
            return false;
        }

        try {
            return service.isSetDiscoveryInProgress(setId);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return false;
    }

    /**
     * Locks/Unlocks a given coordinated set or subset of set members for exclusive access.
     * The result of this lock/unlock operation is returned in
     * BluetoothCsipCallbacks#onLockStatusChanged callback.
     *
     * @param setId    Identifier of the coordinated Set.
     * @param devices  List of BluetoothDevice for which Lock value has to be changed.
     *                 If this parameter is passed as null, all set members in the
     *                 mentioned set will be LOCKED/UNLOCKED.
     * @param value    Value of the lock which required to be changed.
     *                 0x01 – Unlock (#UNLOCK)
     *                 0x02 - Lock (#LOCK)
     * @return true, if operation was initiated successfully.
     */
    public boolean setLockValue(int setId, List<BluetoothDevice> devices, int value) {
        if (DBG) log("setLockValue() : setId = " + setId + ", lock value: " + value);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return false;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't use lock operations.");
            return false;
        }

        try {
            service.setLockValue(mAppId, setId, devices, value);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return true;
    }

    /**
     * Returns Status of the lock for mentioned Coordinated Set.
     *
     * @param setId    Identifier of the coordinated Set.
     * @param devices  List of BluetoothDevice for which Lock value has to be known.
     *                 If this parameter is passed as null, all set members in the
     *                 mentioned set will be queried for lock status.
     * @return true, if operation was initiated successfully.
     * @hide
     */
    public boolean getLockStatus (int setId, List<BluetoothDevice> devices) {
        if (DBG) log("getLockStatus() : setId = " + setId);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return false;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't get lock status.");
            return false;
        }

        try {
            service.getLockStatus(mAppId, setId, devices);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return true;
    }

    /**
     * Creates GATT Connection with remote device for CSIP Profile.
     *
     * <p> This API acts as trigger to start service discovery to identify
     * new coordinate set on remote device once connection has been established
     * successfully. Application calling connect will get
     * BluetoothCsipCallbacks#onNewSetFoundcallback after #onConnectionStateChanged
     * (once connection has been established and set discovery is completed.)
     *
     * @param device  BluetoothDevice instance od remote device with which
     *                Connection is required to be established.
     * @return true, if operation was initiated successfully.
     */
    public boolean connect (BluetoothDevice device) {
        if (DBG) log("connect : device = " + device);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return false;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't connect.");
            return false;
        }

        try {
            service.connect(mAppId, device);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return true;
    }

    /**
     * Initiates GATT disconnection for CSIP Profile.
     *
     * @param device  BluetoothDevice instance of remote device.
     *                This API must be called if application is not
     *                interested in any coordinated set operations.
     * @return true, if operation was initiated successfully.
     */
    public boolean disconnect (BluetoothDevice device) {
        if (DBG) log("disconnect : device = " + device);

        if (!mAppRegistered) {
            Log.e(TAG, "App not registered for CSIP operations." +
                    " Register App using RegisterCsipApp");
            return false;
        }

        final IBluetoothCsip service = getService();
        if (service == null) {
            Log.e(TAG, "Proxy is not attached to CsipService. Can't disconnect");
            return false;
        }

        try {
            service.disconnect(mAppId, device);
        } catch (RemoteException e) {
            Log.e(TAG, "Stack:" + Log.getStackTraceString(new Throwable()));
        }
        return true;
    }

    private static void log(String msg) {
        Log.d(TAG, msg);
    }

    /**
     * Queue the runnable on a {@link Handler} provided by the user, or execute the runnable
     * immediately if no Handler was provided.
     */
    private void runOrQueueCallback(final Runnable cb) {
        if (mHandler == null) {
            try {
                cb.run();
            } catch (Exception ex) {
                Log.w(TAG, "Unhandled exception in callback", ex);
            }
        } else {
            mHandler.post(cb);
        }
    }
}
