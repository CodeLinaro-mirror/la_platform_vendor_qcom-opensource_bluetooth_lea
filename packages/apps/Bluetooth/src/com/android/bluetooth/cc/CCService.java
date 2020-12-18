/*
 *Copyright (c) 2020-2021, The Linux Foundation. All rights reserved.
 *Not a contribution
 */

/*
 * Copyright 2012 The Android Open Source Project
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

package com.android.bluetooth.cc;

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothProfile;
import com.android.bluetooth.btservice.ProfileService;
import android.bluetooth.BluetoothUuid;
import com.android.bluetooth.hfp.HeadsetSystemInterface;
//import com.android.bluetooth.hfp.HeadsetObjectsFactory;
import android.content.SharedPreferences;
import android.os.UserManager;
import android.util.Log;
import android.os.Message;
import android.os.Binder;
import android.os.IBinder;

import android.annotation.Nullable;
import android.bluetooth.BluetoothHeadset;
import android.content.BroadcastReceiver;
import android.content.Context;
import android.content.Intent;
import android.content.IntentFilter;
import android.media.AudioManager;
import android.net.Uri;
import android.os.BatteryManager;
import android.os.Handler;
import android.os.HandlerThread;
import android.os.Looper;
import android.os.ParcelUuid;
import android.os.SystemProperties;
import android.os.UserHandle;
import android.telephony.PhoneNumberUtils;
import android.telecom.PhoneAccount;
import android.util.Log;

import com.android.bluetooth.hfp.HeadsetService;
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
import java.util.Arrays;
import java.util.concurrent.TimeUnit;

/**
 * Provides Bluetooth CC profile as a service in the Bluetooth application.
 * @hide
 */
public class CCService extends ProfileService {

    private static final String TAG = "CCService";
    private static final String DISABLE_INBAND_RINGING_PROPERTY =
             "persist.bluetooth.disableinbandringing";
    private static final boolean DBG = true;
    private static final int[] CONNECTING_CONNECTED_STATES =
               {BluetoothProfile.STATE_CONNECTING, BluetoothProfile.STATE_CONNECTED};
    private static final int DIALING_OUT_TIMEOUT_MS = 10000;
    private static CCService sCCService;
    private BroadcastReceiver mBondStateChangedReceiver;

    //private CallControlState[] mCallState;
    private CallControlState mCallState;
    private BluetoothDevice mActiveDevice;
    private AdapterService mAdapterService;
    private HeadsetSystemInterface mSystemInterface;
    private CCNativeInterface mNativeInterface;
    private static CCService sInstance = null;
    private Context mContext  = null;;
    private CcsMessageHandler mHandler;
    private HandlerThread mHandlerThread;
    private int mMaxConnectedAudioDevices = 1;
    private boolean  InBandRingtoneSupport = false;
    private static int numofCalls = 0;
    private boolean mVirtualCallStarted;
   // Non null value indicates a pending dialing out event is going on
    private DialingOutTimeoutEvent mDialingOutTimeoutEvent;
     private boolean mStarted;
     private boolean mCreated;
     private boolean mDisconnectAll;
    private static final String VOIP_CALL_NUMBER = "10000000";
    public static final String ACTION_CONNECTION_STATE_CHANGED =
                "com.android.bluetooth.cc.action.CONNECTION_STATE_CHANGED";
    //native event
    static final int EVENT_TYPE_CONNECTION_STATE_CHANGED = 1;
    static final int EVENT_TYPE_CALL_CONTROL_POINT_CHANGED = 2;
    static final int EVENT_TYPE_CALL_STATE_CHANGED = 3;
    static final int EVENT_TYPE_CLCC_CHANGED = 4;
    //CC to JNI update
    static final int CALL_STATE_UPDATE = 5;
    static final int CALL_CONTROL_POINT_OPCODES_SUPPORTED_UPDATE =6;
    static final int CALL_BEARER_NAME_UPDATE = 7;
    static final int CALL_BEARER_TECHNOLOGY_CHANGED_UPDATE = 8;
    static final int CALL_BEARER_UCI_UPDATE = 9;
    static final int BEARER_CURRENT_CALL_LIST_UPDATE =10;
    static final int CALL_CONTROL_POINT_UPDATE = 11;
    static final int CONTENT_CONTROL_ID_UPDATE = 12;
     static final int DIALING_OUT_RESULT = 14;

    @Override
    protected IProfileServiceBinder initBinder() {
        return new CcBinder(this);
    }

    @Override
    protected void create() {
        Log.i(TAG, "create()");
        if (mCreated) {
            throw new IllegalStateException("create() called twice");
        }
        mCreated = true;
    }

    @Override
    protected void cleanup() {
        Log.i(TAG, "cleanup()");
    }

    @Override
    protected boolean start() {
        Log.i(TAG, "start()");
        if (sCCService != null) {
            Log.w(TAG, "CCService is already running");
            return true;
        }
        if (DBG) {
            Log.d(TAG, "Create CCService Instance");
        }

        mContext = this;
        mAdapterService = Objects.requireNonNull(AdapterService.getAdapterService(),
                "AdapterService cannot be null when CCService starts");
        mNativeInterface = Objects.requireNonNull(CCNativeInterface.getInstance(),
                "CcNativeInterface cannot be null when CcService starts");
        // Step 2: Get maximum number of connected audio devices
        mMaxConnectedAudioDevices = mAdapterService.getMaxConnectedAudioDevices();
        Log.i(TAG, "Max connected audio devices set to " + mMaxConnectedAudioDevices);

        //Have an handle to APM rather than system Interface
    //<TBD> need to check is it required>
        if (mHandler != null) {
           mHandler = null;
        }
        HandlerThread thread = new HandlerThread("BluetoothCCSHandler");
        thread.start();
        Looper looper = thread.getLooper();
        mHandler = new CcsMessageHandler(looper);

        mNativeInterface.init(mMaxConnectedAudioDevices,InBandRingtoneSupport);
        Log.d(TAG, "cc native init done");
        IntentFilter filter = new IntentFilter();
        //mSystemInterface = HeadsetService.getSystemInterfaceObj();
        filter.addAction(BluetoothDevice.ACTION_BOND_STATE_CHANGED);
        mBondStateChangedReceiver = new BondStateChangedReceiver();
        mContext.registerReceiver(mBondStateChangedReceiver, filter);
        setCCService(this);
        return true;
    }

    @Override
    protected boolean stop() {
    Log.i(TAG, "stop()");
        if (sCCService == null) {
           Log.w(TAG, "stop() called before start()");
           return true;
        }
        // Step 8: Mark service as stopped
        setCCService(null);
        // Cleanup native interface
        mNativeInterface.cleanup();
        mNativeInterface = null;
        mContext.unregisterReceiver(mBondStateChangedReceiver);
        // Clear AdapterService
        mAdapterService = null;
        mMaxConnectedAudioDevices = 1;
        return true;
    }

    private static synchronized void setCCService(CCService instance) {
        if (DBG) {
            Log.d(TAG, "setCCService(): set to: " + instance);
        }
        sCCService = instance;
    }
   /**
   * Get the CCService instance
   * @return CCService instance
   */

    public static synchronized CCService getCCService() {
        if (sCCService == null) {
            Log.w(TAG, "getCCService(): service is null");
            return null;
        }
        return sCCService;
    }

    public static void clearCcInstance () {
        Log.v(TAG, "clearing CC instatnce");
        sInstance = null;
        Log.v(TAG, "After clearing CC instatnce ");
    }

    public boolean CallControlOptionalFeatures(int feature, BluetoothDevice device) {
       feature = 0x00111111;
       mNativeInterface.CallControlOptionalFeatures(feature);
       return true;
    }

    public boolean BearerProviderNameUpdate(String name, BluetoothDevice device) {
       mNativeInterface.BearerProviderName(name, device);
       return true;
    }

    public boolean BearerProviderTechnology (int  tech_type, BluetoothDevice device)  {
      mNativeInterface.BearerProviderTechnology(tech_type, device);
      return true;
    }

    public boolean UpdateSignalStrength(int signal) {
       mNativeInterface.UpdateSignalStrength(signal);
       return true;
     }

    public boolean callControlResponse(int op, int index, int status) {
       mNativeInterface.callControlResponse(op, index, status);
       return true;
    }

    boolean isVirtualCallStarted() {
        enforceCallingOrSelfPermission(BLUETOOTH_PERM, "Need BLUETOOTH permission");
        return mVirtualCallStarted;
    }

    boolean stopScoUsingVirtualVoiceCall() {
        enforceCallingOrSelfPermission(BLUETOOTH_ADMIN_PERM, "Need BLUETOOTH_ADMIN permission");
        Log.i(TAG, "stopScoUsingVirtualVoiceCall: " + Utils.getUidPidString());
            // 1. Check if virtual call has already started
         if (!mVirtualCallStarted) {
            Log.w(TAG, "stopScoUsingVirtualVoiceCall: virtual call not started");
             return false;
         }
         mVirtualCallStarted = false;
            // 2. Send virtual phone state changed to close SCO
         phoneStateChanged(0, 0, CCHalConstants.CALL_STATE_IDLE, "", 0, "", true);
         return true;
   }

   public void clccResponse(int index, int direction, int status, int mode, boolean mpty,
                 String number, int type) {
      int flags = (direction & 0xfe);
      int state ;
      if (index != 0) {
      /*   mCallState  = new CallControlState();
         mCallState.mIndex = new int[1];
         mCallState.mState = new int[1];
         mCallState.mFlags = new int[1];
         mCallState.mIndex[numofCalls] = index;
         mCallState.mState[numofCalls] = status;
         mCallState.mFlags[numofCalls] = flags;
         mCallState.mNumber[numofCalls] = number;
         mCallState.mType[numofCalls] = type;
         numofCalls++; */
       }
       if (index == 0) {
          Log.i(TAG, "clccResponse: end index= " + index);
        //  mNativeInterface.CallState(mCallState.mIndex, mCallState.mState, mCallState.mFlags);
        //  mNativeInterface.updateCurrentCallList(numofCalls,mCallState.mIndex, mCallState.mState,
          //                    mCallState.mFlags, mCallState.mNumber, mCallState.mType );
          numofCalls = 0;
       }
    }

    class DialingOutTimeoutEvent implements Runnable {
       BluetoothDevice mDialingOutDevice;
       DialingOutTimeoutEvent(BluetoothDevice fromDevice) {
        mDialingOutDevice = fromDevice;
       }
       @Override
       public void run() {
           mDialingOutTimeoutEvent = null;
       }
       @Override
       public String toString() {
           return "DialingOutTimeoutEvent[" + mDialingOutDevice + "]";
       }
    }

    /**
     * Dial an outgoing call as requested by the remote device
     *
     * @param fromDevice remote device that initiated this dial out action
     * @param dialNumber number to dial
     * @return true on successful dial out
     */

    @VisibleForTesting(visibility = VisibleForTesting.Visibility.PACKAGE)
    public boolean dialOutgoingCall(BluetoothDevice fromDevice, String dialNumber) {

            Log.i(TAG, "dialOutgoingCall: from " + fromDevice);
            if (mDialingOutTimeoutEvent != null) {
                Log.e(TAG, "dialOutgoingCall, already dialing by " + mDialingOutTimeoutEvent);
                return false;
            }
            if (isVirtualCallStarted()) {
                if (!stopScoUsingVirtualVoiceCall()) {
                    Log.e(TAG, "dialOutgoingCall failed to stop current virtual call");
                    return false;
                }
            }
            Intent intent = new Intent(Intent.ACTION_CALL_PRIVILEGED,
                    Uri.fromParts(PhoneAccount.SCHEME_TEL, dialNumber, null));
            intent.setFlags(Intent.FLAG_ACTIVITY_NEW_TASK);
            startActivity(intent);
            mDialingOutTimeoutEvent = new DialingOutTimeoutEvent(fromDevice);
            if (mHandler != null) {
                mHandler.postDelayed(mDialingOutTimeoutEvent, DIALING_OUT_TIMEOUT_MS);
            } else {
                Log.w(TAG, "dialOutgoingCall: mStateMachinesThread is null");
            }
            return true;

    }

    private void processDialCall(BluetoothDevice device,String number) {
          String dialNumber;
          if (number.charAt(0) == '>') {
            // Yuck - memory dialling requested.
            // Just dial last number for now
            if (number.startsWith(">9999")) { // for PTS test
                Log.w(TAG, "Number is too big");
             //   mNativeInterface.atResponseCode(mDevice, HeadsetHalConstants.AT_RESPONSE_ERROR, 0);
                return;
            }
            // Remove trailing ';'
            if (number.charAt(number.length() - 1) == ';') {
                number = number.substring(0, number.length() - 1);
            }
            dialNumber = PhoneNumberUtils.convertPreDial(number);
        }
    }

    private void getBlcc() {
        if (isVirtualCallStarted()) {
            // In virtual call, send our phone number instead of remote phone number
            // some carkits cross-check subscriber number( fetched by AT+CNUM) against
            // number sent in clcc and reject sco connection.
            String phoneNumber = VOIP_CALL_NUMBER;
            if (phoneNumber == null) {
                phoneNumber = "";
            }
            int type = PhoneNumberUtils.toaFromString(phoneNumber);
           Log.i(TAG,"processAtClcc phonenumber = "+ phoneNumber + " type = " + type);
            // call still in dialling or alerting state
        //   mNativeInterface.clccResponse(device, 0, 0, 0, 0, false, "", 0);
        } else {
            // In Telecom call, ask Telecom to send send remote phone number
            if (!mSystemInterface.listCurrentCalls()) {
                Log.e(TAG, "processAtClcc: failed to list current calls ");
               // mNativeInterface.clccResponse(device, 0, 0, 0, 0, false, "", 0);
            } else {
         //       sendMessageDelayed(CLCC_RSP_TIMEOUT, device, CLCC_RSP_TIMEOUT_MS);
            }
        }
    }

    public  boolean  phoneStateChanged(int numActive, int numHeld, int callState, String number, int type,
                       String name, boolean isVirtualCall)    {
     // Should stop all other audio mode in this case
        if ((numActive + numHeld) > 0 || callState != CCHalConstants.CALL_STATE_IDLE) {
           if (!isVirtualCall && mVirtualCallStarted) {
              // stop virtual voice call if there is an incoming Telecom call update
              stopScoUsingVirtualVoiceCall();
           }
           getBlcc();
        } else {
          // ignore CS non-call state update when virtual call started
          if (!isVirtualCall && mVirtualCallStarted) {
            Log.i(TAG, "Ignore CS non-call state update");
            return true;
          }
        }
       return true;
   }

   private boolean ContentControlID(int ccid) {
       mNativeInterface.contentControlId(ccid);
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

    public boolean onCallControlPointChangedRequest ( int op, int call_index, String dialNumber, BluetoothDevice device ) {
       Log.d(TAG, " CallControlPointChangedRequest opcode  : " + op) ;
       //call APM api
       switch(op) {
         case CCHalConstants.BTCC_OP_ACCEPT:
            if (mCallState.mState == CCHalConstants.CALL_STATE_INCOMING)
            //mSystemInterface.answerCall(device);
            break;
         case CCHalConstants.BTCC_OP_TERMINATE:
             //mSystemInterface.hangupCall(device);
             break;
         case CCHalConstants.BTCC_OP_LOCAL_HLD:
            //mSystemInterface.processChld(call_index);
            break;
         case CCHalConstants.BTCC_OP_LOCAL_RETRIEVE:
            break;
         case CCHalConstants.BTCC_OP_ORIGINATE:
            //dialOutgoingCall(device, dialNumber);
            break;
         case CCHalConstants.BTCC_OP_JOIN:
            break;
        }
        return true;
    }

    public boolean SetActiveDevices(List<BluetoothDevice> devices, int setId) {
        //<TBD> need to check
       //mNativeInterface.setActiveDevice(devices[0], setId);
      return true;
    }
    private void ccDelay(int time) {
       Log.v(TAG, " delay time : " + time) ;
       try
       {
            Thread.sleep(time);
       }
       catch(InterruptedException ex)
       {
           Thread.currentThread().interrupt();
       }
       Log.v(TAG, "sleep complete") ;
    }

    public void onConnectionStateChanged(BluetoothDevice device, int status) {
       Log.v(TAG, "onConnectionStateChanged: address=" + device.toString());
       if (status == 0)  {
          return;
       }
       int i =0;
    }

    public int updateCurentCallList(int index[], int state[],int flags[],  BluetoothDevice device) {
        Log.v(TAG, "updateCurentCallList:  state " + state);
        return 0;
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

    }

     /** Handles CCS messages. */
    private final class CcsMessageHandler extends Handler {
        private CcsMessageHandler(Looper looper) {
            super(looper);
        }
         @Override
        public void handleMessage(Message msg) {

           if (DBG) Log.v(TAG, "CcsMessageHandler: received message=" + msg.what);

           switch (msg.what) {
              case CALL_CONTROL_POINT_OPCODES_SUPPORTED_UPDATE:
                 break;
              case CALL_BEARER_NAME_UPDATE:
                 break;
              case CALL_BEARER_TECHNOLOGY_CHANGED_UPDATE:
                 break;
              case CALL_STATE_UPDATE:
                 break;
              case EVENT_TYPE_CONNECTION_STATE_CHANGED:
                 break;
              case EVENT_TYPE_CALL_CONTROL_POINT_CHANGED:
                 break;
              case DIALING_OUT_RESULT:
                if (msg.arg1 == 1) {
                   Log.d(TAG, "Ccs dial out success");
                }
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

    static class CcBinder extends Binder implements IProfileServiceBinder {
        private CCService mService;

        private CCService getService() {
            if (!Utils.checkCaller()) {
                Log.w(TAG, "CC call not allowed for non-active user");
                return null;
            }

            if (mService != null && mService.isAvailable()) {
                return mService;
            }
            return null;
        }

        CcBinder(CCService svc) {
            mService = svc;
        }

    @Override
        public void cleanup() {
            mService = null;
        }
    }
}
