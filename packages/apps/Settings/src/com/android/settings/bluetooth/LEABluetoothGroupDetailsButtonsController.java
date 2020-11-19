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

package com.android.settings.bluetooth;

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothCsip;
import android.content.Context;
import android.util.Log;
import android.view.View;

import androidx.preference.PreferenceFragmentCompat;
import androidx.preference.PreferenceScreen;

import java.util.ArrayList;
import java.util.List;

import com.android.settings.R;
import com.android.settings.connecteddevice.ConnectedDeviceDashboardFragment;
import com.android.settings.widget.LEABluetoothGroupOptionsPreference;
import com.android.settingslib.bluetooth.BluetoothCallback;
import com.android.settingslib.bluetooth.CachedBluetoothDevice;
import com.android.settingslib.core.lifecycle.Lifecycle;

/**
    * This class adds Group action buttons: one to connect/disconnect from a device
    * (depending on the current connected state of all devices in this group ), and
    * one to "forget" (ie unpair) the device and one for to refresh devices.
*/
public class LEABluetoothGroupDetailsButtonsController extends LEABluetoothGroupDetailsController {

    private static final boolean DBG = ConnectedDeviceDashboardFragment.DBG_GROUP;
    private static String TAG = "LEABluetoothGroupDetailsButtonsController";
    private static final String KEY_GROUP_OPTIONS = "group_options";
    private boolean mConnectButtonInitialized;
    private LEABluetoothGroupOptionsPreference mGroupOptions;
    private boolean mIsUpdate = false;
    private int mSetId;
    private GroupUtils mGroupUtils;
    private int mSetSize = -1;
    private int mDiscoveredSize = 0;
    private boolean isRefreshClicked = false;
    private ArrayList<CachedBluetoothDevice> mDevicesList = new ArrayList<CachedBluetoothDevice>();


    public LEABluetoothGroupDetailsButtonsController(Context context,
            PreferenceFragmentCompat fragment, int  setId, Lifecycle lifecycle) {
        super(context, fragment, setId, lifecycle);
        mSetId = setId;
        mGroupUtils = new GroupUtils(context);
        mSetSize = mGroupUtils.getCoordinatedSetSize(mSetId);
    }

    @Override
    protected void init(PreferenceScreen screen) {
        if (DBG) {
            Log.d(TAG, "init ");
        }
        mGroupOptions = ((LEABluetoothGroupOptionsPreference)
                screen.findPreference(getPreferenceKey()));
        mGroupOptions.setTextViewText(mContext.getString(R.string.set_id)
                + mGroupUtils.getSetTitle(mSetId));
        mGroupOptions.setForgetButtonText(R.string.forget_group);
        mGroupOptions.setForgetButtonOnClickListener((View) -> onForgetButtonPressed());
        mGroupOptions.setForgetButtonEnabled(true);
        mGroupOptions.setTexStatusText(R.string.active);
        mGroupOptions.setConnectButtonText(R.string.connect_group);
        mGroupOptions.setConnectButtonOnClickListener((View) -> onConnectButtonPressed());
        mGroupOptions.setDisconnectButtonText(R.string.disconnect_group);
        mGroupOptions.setDisconnectButtonOnClickListener((View) -> onDisConnectButtonPressed());
        mGroupOptions.setCancelRefreshButtonText(R.string.cancel_refresh_group);
        mGroupOptions.setCancelRefreshButtonOnClickListener(
                (View) -> onCacelRefreshButtonPressed());
        mGroupOptions.setCancelRefreshButtonVisible(false);
        mGroupOptions.setRefreshButtonText(R.string.refresh_group);
        mGroupOptions.setRefreshButtonOnClickListener((View) -> onRefreshButtonPressed());
        mGroupOptions.setRefreshButtonVisible(false);
        mIsUpdate = true;

        BluetoothDevice bassMemberDevice = mGroupUtils.getAnyBassConnectedDevice(mSetId);
        boolean addLeSource = false;
         if (bassMemberDevice != null) {
            //atleast one of the member BASS is connected enable "Add LE source"
            addLeSource = true;
         }
         mGroupOptions.setAddLeSourceGroupButtonText(R.string.addle_source_group);
         mGroupOptions.setAddLeSourceGroupButtonEnabled(addLeSource);
         mGroupOptions.setAddLeSourceGroupButtonVisible(addLeSource);
         if (addLeSource) {
             mGroupOptions.setAddLeSourceGroupButtonOnClickListener((View) -> onAddLeSourceGroupButtonPressed());
         }
    }

    @Override
    public void onConnectionStateChanged(CachedBluetoothDevice cachedDevice, int state) {
        if (DBG) {
            Log.d(TAG, "onConnectionStateChanged cachedDevice "+cachedDevice +" state "+state);
        }
        if (mGroupUtils.isUpdate(mSetId, cachedDevice)) {
            refresh();
        }
    }

    @Override
    public void onProfileConnectionStateChanged(CachedBluetoothDevice cachedDevice,
            int state, int bluetoothProfile) {
        if (DBG) {
            Log.d(TAG, "onProfileConnectionStateChanged cachedDevice " + cachedDevice
                    + " state " + state);
        }
        if (mGroupUtils.isUpdate(mSetId, cachedDevice)) {
            refresh();
        }
    }

    @Override
    public void onDeviceBondStateChanged(CachedBluetoothDevice cachedDevice, int bondState) {
        boolean isUpdated = false;
        if (bondState == BluetoothDevice.BOND_BONDED) {
            isUpdated = mGroupUtils.addDevice(mDevicesList, mSetId, cachedDevice);
        } else if (bondState == BluetoothDevice.BOND_NONE) {
            isUpdated = mGroupUtils.removeDevice(mDevicesList, mSetId, cachedDevice);
        }
        if (isUpdated) {
            mDiscoveredSize = mDevicesList.size();
        }
        if (DBG) {
            Log.d(TAG, "onDeviceBondStateChanged cachedDevice " + cachedDevice
                    + " name " + cachedDevice.getName() + " bondState " + bondState
                    +" isUpdated " + isUpdated + " mDiscoveredSize " + mDiscoveredSize);
        }
        if (isUpdated) {
            updateProgressScan();
            refresh();
        }
    }
    private void onAddLeSourceGroupButtonPressed() {
        mGroupUtils.launchAddLeSourceGroup(mSetId);
    }
    @Override
    public void onStop() {
        if (DBG) {
            Log.d(TAG, "onStop ");
        }
        super.onStop();
        disableScanning();
    }

    @Override
    public void onSetDiscoveryStatusChanged (int setId, int status, int reason) {
        if (DBG) {
            Log.d(TAG, "onSetDiscoveryStatusChanged " + setId + " status :" + status
                    + " Reason :" + reason);
        }
        if (setId == mSetId) {
            if (isRefreshClicked && status == BluetoothCsip.SET_DISCOVERY_STOPPED ) {
                isRefreshClicked = false;
            }
            updateProgressScan();
        }
    }

    @Override
    protected void loadDevices() {
        mDevicesList = mGroupUtils.getCahcedDevice(mSetId);
        mDiscoveredSize = mDevicesList.size();
        if (DBG) {
            Log.d(TAG, "loadDevices mSetId " + mSetId + " mSetSize " + mSetSize
                    + " mDiscoveredSize " + mDiscoveredSize);
        }
        updateProgressScan();
    }

    @Override
    protected void refresh() {
        if (DBG) {
            Log.d(TAG, " refresh");
        }
        boolean isBusy = false;
        boolean showConnect = false;
        boolean showDisconnect = false;
        boolean isActive = false;
        List<CachedBluetoothDevice> devicesList = new ArrayList<>(mDevicesList);
        if (DBG) {
            Log.d(TAG, "updateFlags list " + devicesList + " size " + devicesList.size());
        }
        for (CachedBluetoothDevice cacheDevice : devicesList) {
            if (DBG) {
                Log.d(TAG, "refresh cacheDevice " + cacheDevice + " connected "
                     + cacheDevice.isConnected() +" busy " + cacheDevice.isBusy());
            }
            if (!isBusy && cacheDevice.isBusy()) {
                isBusy = true;
                mIsUpdate = true;
            }
            if (!showDisconnect && cacheDevice.isConnected()) {
                showDisconnect = true;
                mIsUpdate = true;
            } else if (!showConnect && !cacheDevice.isConnected()) {
                showConnect = true;
                mIsUpdate = true;
            } if((!isActive) && cacheDevice.isConnected()
                    && (cacheDevice.isActiveDevice(BluetoothProfile.A2DP)
                    || cacheDevice.isActiveDevice(BluetoothProfile.HEADSET)
                    || cacheDevice.isActiveDevice(BluetoothProfile.HEARING_AID))) {
                isActive = true;
            }
        }
        if (DBG) {
            Log.d(TAG, "refresh isBusy " + isBusy + " showConnect " + showConnect
                    + " showDisconnect :" + showDisconnect +" isActive " + isActive
                    + " mIsUpdate " + mIsUpdate);
        }
        if (!mIsUpdate) {
            return;
        }
        mGroupOptions.setConnectButtonEnabled(!isBusy);
        mGroupOptions.setDisconnectButtonEnabled(!isBusy);
        mGroupOptions.setRefreshButtonEnabled(!isBusy);
        mGroupOptions.setCancelRefreshButtonEnabled(!isBusy);
        mGroupOptions.setDisconnectButtonEnabled(showDisconnect);
        mGroupOptions.setDisconnectButtonVisible(showDisconnect);
        mGroupOptions.setConnectButtonEnabled(showConnect);
        mGroupOptions.setConnectButtonVisible(showConnect);
        mGroupOptions.setTvStatusVisible(isActive);
        mIsUpdate = false;

        BluetoothDevice bassMemberDevice = mGroupUtils.getAnyBassConnectedDevice(mSetId);
        boolean addLeSource = false;
         if (bassMemberDevice != null) {
            //atleast one of the member BASS is connected enable "Add LE source"
            addLeSource = true;
         }
         mGroupOptions.setAddLeSourceGroupButtonText(R.string.addle_source_group);
         mGroupOptions.setAddLeSourceGroupButtonEnabled(addLeSource);
         mGroupOptions.setAddLeSourceGroupButtonVisible(addLeSource);
         if (addLeSource) {
             mGroupOptions.setAddLeSourceGroupButtonOnClickListener((View) -> onAddLeSourceGroupButtonPressed());
         }
    }

    @Override
    public String getPreferenceKey() {
        return KEY_GROUP_OPTIONS;
    }

    private void onForgetButtonPressed() {
        if (DBG) {
            Log.d(TAG, "onForgetButtonPressed");
        }
        LEAForgetGroupDialogFragment fragment = LEAForgetGroupDialogFragment.newInstance(mSetId);
        fragment.show(mFragment.getFragmentManager(), LEAForgetGroupDialogFragment.TAG);
    }

    private void onConnectButtonPressed() {
        disableScanning();
        boolean connect = mGroupUtils.connectGroup(mSetId);
        if (DBG) {
            Log.d(TAG, "onConnectButtonPressed connect " + connect);
        }
    }

    private void onDisConnectButtonPressed() {
        disableScanning();
        boolean disconnect =  mGroupUtils.disconnectGroup(mSetId);
        if (DBG) {
            Log.d(TAG, "onDisConnectButtonPressed disconnect " + disconnect);
        }
    }

    private void onRefreshButtonPressed() {
        isRefreshClicked = mGroupUtils.startSetDiscovery(mSetId);
        if (DBG) {
            Log.d(TAG, "onRefreshButtonPressed isRefreshClicked " + isRefreshClicked);
        }

    }

    private void onCacelRefreshButtonPressed() {
        isRefreshClicked = false;
        boolean stopDiscovery = mGroupUtils.stopSetDiscovery(mSetId);
        if (DBG) {
            Log.d(TAG, "onCacelRefreshButtonPressed stopDiscovery " + stopDiscovery);
        }
    }

    private void updateProgressScan() {
        boolean showRefresh = false;
        if ((mSetSize >0) && (mSetSize > mDiscoveredSize)) {
            showRefresh = true;
        }
        boolean isRefreshing = mGroupUtils.isSetDiscoveryInProgress(mSetId);
        if (showRefresh) {
            if (isRefreshing) {
                mGroupOptions.setProgressScanVisible(true);
                mGroupOptions.setRefreshButtonVisible(false);
                mGroupOptions.setCancelRefreshButtonVisible(true);
            } else {
                mGroupOptions.setProgressScanVisible(false);
                mGroupOptions.setRefreshButtonVisible(true);
                mGroupOptions.setCancelRefreshButtonVisible(false);
            }
        } else {
            mGroupOptions.setProgressScanVisible(showRefresh);
            mGroupOptions.setCancelRefreshButtonVisible(showRefresh);
            mGroupOptions.setRefreshButtonVisible(showRefresh);
       }
       if (DBG) {
           Log.d(TAG, "updateProgressScan showRefresh " + showRefresh
                   + ", isRefreshing " + isRefreshing + " mDiscoveredSize " + mDiscoveredSize);
       }
    }

    private void disableScanning () {
        if (isRefreshClicked) {
            mGroupUtils.stopSetDiscovery(mSetId);
        }
    }
}
