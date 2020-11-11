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

import androidx.preference.Preference;
import androidx.preference.PreferenceGroup;
import androidx.preference.PreferenceScreen;

import java.util.ArrayList;
import java.util.Collection;
import java.util.List;

import com.android.settings.connecteddevice.ConnectedDeviceDashboardFragment;
import com.android.settings.widget.GearPreference.OnGearClickListener;
import com.android.settings.widget.LEAPreferenceCategory;
import com.android.settingslib.bluetooth.CachedBluetoothDevice;
import com.android.settingslib.bluetooth.CachedBluetoothDeviceManager;
import com.android.settingslib.bluetooth.CsipClientProfile;
import com.android.settingslib.bluetooth.LocalBluetoothProfileManager;
import com.android.settings.R;

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothProfile;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.CoordinatedSet;
import android.content.Context;
import android.os.SystemProperties;
import android.text.TextUtils;
import android.util.Log;
import com.android.settingslib.bluetooth.LocalBluetoothProfileManager;
import com.android.settingslib.bluetooth.LocalBluetoothManager;
import com.android.settingslib.bluetooth.BassclientProfile;
import java.util.concurrent.FutureTask;
import com.android.settings.core.SubSettingLauncher;
import android.app.settings.SettingsEnums;
import java.util.concurrent.ExecutionException;
import android.os.Bundle;

/**
 * GroupUtils is a helper class that contains various
 * LE Audio methods for add preference , remove preference, and group actions
 */
public class GroupUtils {

    public static final String TAG_GROUP = "Group";
    private static final String TAG = "GroupUtilss";
    private static final boolean D = ConnectedDeviceDashboardFragment.DBG_GROUP;
    private static final boolean V = true;//Log.isLoggable(TAG, Log.VERBOSE);
    private Context mCtx;
    private CachedBluetoothDeviceManager mCacheDeviceNamanger;
    private CsipClientProfile mCsipClientProfile;
    private CoordinatedSet mCoordinatedSet;
    private static final int INVALID_SIZE = 0;
    private static final int INVALID_SETID = -1;
    private boolean mIsCsipDisabled = true;
    public static final int SET_START_VAL = 1;
    private static final String PROPERTY_CSIP= "persist.vendor.service.bt.leaudio";
    private boolean mIsCsipEnabled;

    //BASS part
    private boolean mAddLeSource = false;
    protected LocalBluetoothProfileManager mProfileManager;
    private LocalBluetoothManager mLocalBluetoothManager;
    private  BassclientProfile mBassProfile = null;
    private Context mContext;
    /*
     * Returns whether if the device is group device.
     */
    boolean isGroupDevice(CachedBluetoothDevice cachedDevice) {
        if (!mIsCsipEnabled) {
            loge(" csipProfile not enabled");
            return false;
        }
        if (!cachedDevice.isGroupDevice()) {
            if (cachedDevice.isTypeUnKnown()) {
                int type = cachedDevice.getDevice().getDeviceType();
                updateCsipStatus(cachedDevice, type);
            }
        }
        if (D) {
            Log.d(TAG, "isGroupDevice " + cachedDevice.isGroupDevice() + cachedDevice
                    + " name " + cachedDevice.getName() + " type "  +  cachedDevice.getmType());
        }
        return cachedDevice.isGroupDevice();
    }

    String getSetTitle(int setId) {
        return " " + (setId + SET_START_VAL);
    }

    /*
     * Get set id associated with this device
     */
    int getSetId(CachedBluetoothDevice device) {
        int setId = device.getSetId();
        if (setId == -1) {
            loge(" setId is -1");
        }
        if (D) {
            Log.d(TAG, "getSetId " + setId + " device " + device + " addr " + device.getAddress());
        }
        return setId;
    }

    private void updateCsipStatus(CachedBluetoothDevice device, int setId) {
            device.setDeviceType(setId);
        CachedBluetoothDevice  cacheDevice = mCacheDeviceNamanger.findDevice(device.getDevice());
        if (cacheDevice != null) {
            cacheDevice.setDeviceType(setId);
            if (D) {
                Log.d(TAG, "updateCsipStatus updated " + device + " " + setId);
            }
        } else {
            loge("updateCsipStatus failed  " + device + " setId " + setId);
        }
    }

    public GroupUtils(Context ctx) {
        mCtx = ctx;
        mCacheDeviceNamanger = Utils.getLocalBtManager(mCtx).getCachedDeviceManager();
        isCsipEnabled();
        mContext = ctx;
        mLocalBluetoothManager = Utils.getLocalBtManager(mContext);
        if (mLocalBluetoothManager == null) {
            Log.e(TAG, "Bluetooth is not supported on this device");
            return;
        }
        mProfileManager = mLocalBluetoothManager.getProfileManager();
        mBassProfile = mProfileManager.getBassclientProfile();
    }

    private int getSetId(Preference preference) {
        CachedBluetoothDevice dev = null;
        int setid = -1;
        if (preference instanceof BluetoothDevicePreference) {
            dev = ((BluetoothDevicePreference) preference).getBluetoothDevice();
            setid = getSetId(dev);
        }
        if (setid == -1) {
            loge("Set id not found " + dev.getAddress());
        }
        return setid;
    }

    private boolean isNewGroup(int id, ArrayList< LEAPreferenceCategory> groupList) {
        boolean isNew = true;
        for (int i = 0; i< groupList.size() - 1; i++) {
            LEAPreferenceCategory tempGroup = groupList.get(i);
            if (tempGroup == null) {
                loge("isNewGroup  tempGroup null");
                return false;
            }
            int val = tempGroup.getSetId();
            if (D) {
                Log.d(TAG, "isNewGroup val " + val + " key " + tempGroup.getKey());
            }
            if (id == val) {
                isNew = false;
                break;
            }
          }
          if (D) {
              Log.d(TAG, "isNewGroup id  " + id + "  val " + isNew);
          }
          return isNew;
    }

    private boolean isAllFilled(int id, ArrayList< LEAPreferenceCategory> groupList) {
        boolean filled = true;
        for (int i = 0; i< groupList.size() - 1; i++) {
            LEAPreferenceCategory tempGroup = groupList.get(i);
            if (tempGroup == null) {
                loge("isAllFilled");
                return false;
            }
            int val = tempGroup.getSetId();
            if (id == val) {
                filled = false;
                break;
            }
          }
          return filled;
    }


    private LEAPreferenceCategory getParentGroup(ArrayList< LEAPreferenceCategory> groupList,
            Preference preference) {
        LEAPreferenceCategory group = null;
        for (int i = 0; i< groupList.size() - 1; i++) {
            LEAPreferenceCategory tempGroup = groupList.get(i);
            if (tempGroup.getPreferenceCount() == 0) {
                group = tempGroup;
                break;
            }
        }
        return group;
    }

    private LEAPreferenceCategory getExistingGroup(ArrayList< LEAPreferenceCategory> mGroupList,
            Preference preference) {
        LEAPreferenceCategory group = null;
        int setId = getSetId(preference);
        for (LEAPreferenceCategory tempGroup : mGroupList) {
            int val = tempGroup.getSetId();
            if (setId == val) {
                group = tempGroup;
                break;
            }
        }
        return group;
    }

    private LEABluetoothGroupSettingsPreference getHedaer(int setId,
            OnGearClickListener listener ) {
        LEABluetoothGroupSettingsPreference headerPreference =
                new LEABluetoothGroupSettingsPreference(mCtx, setId);
        headerPreference.setOnGearClickListener(listener);
        return headerPreference;
    }

    /*
     * Add preference based on below conditions
     * a) Get set id based on Preference
     * b) Check if already group header is present or not
     * c) If new group create header
     * d) Get available LEAPreferenceCategory instance
     * e) Add Header and preference
     * f) If group already present get group based on set id
     * g) Add preference to existing header
     */
    public void addPreference(ArrayList< LEAPreferenceCategory> listCategories,
            Preference preference, OnGearClickListener listener) {
        int setId = getSetId(preference);
        if (setId == -1) {
            loge("addPreference setid is not valid "+ setId);
            return;
        }
        boolean isNewGroup = isNewGroup(setId, listCategories);
        if (D) {
            Log.d(TAG, "addPreference  " + preference + " isNewGroup " + isNewGroup);
        }
        String key ;
        LEAPreferenceCategory group = null;
        if (isNewGroup) {
            LEABluetoothGroupSettingsPreference header = getHedaer(setId, listener);
            group = getParentGroup(listCategories, preference);
            if (group == null) {
                loge("getParentGroup not found for setid " + setId);
                isAllGroupsFilled(listCategories, header);
                return;
            }
            group.setSetId(setId);
            group.addPreference(header);
            group.addPreference(preference);
            group.setVisible(true);
        } else {
            group = getExistingGroup(listCategories, preference);
            if (group == null) {
                loge("getExistingGroup not found for setid " + setId);
                return;
            }
            group.addPreference(preference);
        }
        if (D) {
            Log.d(TAG , "addPreference  key " + group.getKey());
        }
    }

    /*
     * Remove preference based on below conditions
     * a) Get existing Preference Category
     * b) Remove preference from category
     * c) If preference count is one remove header
     */
    public void removePreference(ArrayList< LEAPreferenceCategory> listCategories,
            Preference preference) {
        LEAPreferenceCategory group = getExistingGroup(listCategories, preference);
        if (group == null) {
            loge("removePreference group null ");
            removePreference(listCategories.get(listCategories.size()-1), preference);
            return;
        }
        group.removePreference(preference);
        if (group.getPreferenceCount() == 1) {
            group.setSetId(INVALID_SETID);
            group.removeAll();
            group.setVisible(false);
        }
    }

    /*
     * Remove Header if child count is 0
     */
    private void removePreference(LEAPreferenceCategory leaCategory,
            Preference preference) {
        int size = leaCategory.getPreferenceCount();
        if (size == 0) {
            loge("removePreference Header invalid");
            return;
        }
        int setId = getSetId(preference);
        if (setId == INVALID_SETID) {
            loge("removePreference Header setid is invalid");
            return;
        }
        for (int i=0;i<size; i++) {
            LEABluetoothGroupSettingsPreference headerPreference =
                    (LEABluetoothGroupSettingsPreference) leaCategory.getPreference(i);
            if (D) {
                Log.d(TAG, "removePreference Header headerPreference "
                    + headerPreference + " header id "
                    + headerPreference.getGroupId() + " setid " + setId );
            }
            if (headerPreference.getGroupId() == setId) {
                int chCount = headerPreference.decrementChildCount();
                if (D) {
                    Log.d(TAG,"removePreference Header setidmatch  chCount "+chCount );
                }
                if (chCount <= 0) {
                    leaCategory.removePreference(headerPreference);
                }
            }
        }
    }

    /*
	* If more than nine groups add headers only
	*/
    private void isAllGroupsFilled(ArrayList<LEAPreferenceCategory> listCategories,
            LEABluetoothGroupSettingsPreference preference) {
        boolean isFilled = isAllFilled(-1, listCategories);
        LEAPreferenceCategory group = listCategories.get(listCategories.size() - 1);
        if (isFilled) {
            if (group == null) {
                loge("isAllGroupsFilled received invalid group");
                return;
            }
            if (!group.getKey().contains("remaining")) {
                loge("isAllGroupsFilled not last group");
                return;
            }
            int size = group.getPreferenceCount();
            if (D) {
                Log.d(TAG, "isAllGroupsFilled size " + size);
            }
            boolean found = false;
            for (int i = 0; i < size; i++) {
                if (group.getPreference(i) instanceof LEABluetoothGroupSettingsPreference) {
                    LEABluetoothGroupSettingsPreference pref =
                            (LEABluetoothGroupSettingsPreference )group.getPreference(i);
                    if (preference.getGroupId() == pref.getGroupId()) {
                        found = true;
                        int chCount = pref.incrementChildCound();
                        if(D) {
                            Log.d(TAG, "isAllGroupsFilled updated chCount " + chCount);
                        }
                        break;
                    }
                }
            }
            if (!found) {
                int chCount = preference.incrementChildCound();
                group.addPreference(preference);
                if (D) {
                    Log.d(TAG, "isAllGroupsFilled added chCount " + chCount);
                }
            }
        }
    }

    ArrayList<CachedBluetoothDevice> getCahcedDevice(int setId) {
        Collection<CachedBluetoothDevice> cachedDevices =
                mCacheDeviceNamanger.getCachedDevicesCopy();
        ArrayList<CachedBluetoothDevice> list = new ArrayList<CachedBluetoothDevice>();
        for (CachedBluetoothDevice cachedDevice : cachedDevices) {
            if (cachedDevice != null && isGroupDeviceBonded(cachedDevice)
                    && getSetId(cachedDevice) == setId) {
                list.add(cachedDevice);
            }
        }
        if (D) {
            Log.d(TAG, "getCahcedDevice setId = " + setId + " list " + list+" "+list.size());
        }
        return list;
    }

    public BluetoothDevice getAnyBassConnectedDevice (int setId) {
         BluetoothDevice bassMemberDevice = null;

         CoordinatedSet cSet = mCsipClientProfile.getCoordinatedSet(setId);
         if (cSet == null) {
             Log.e(TAG, "getAnyBassConnectedDevice: cset is null");
            return null;
         }
         List<BluetoothDevice> setMembers = mCoordinatedSet.getCoordinatedSetMembers();
         for (BluetoothDevice dev : setMembers) {
             if (mBassProfile.getConnectionStatus(dev) == BluetoothProfile.STATE_CONNECTED) {
                bassMemberDevice = dev;
                break;
             }
         }
         return bassMemberDevice;
     }

     void launchAddLeSourceGroup(int setId)
     {    //Get any of the BASS Connected CSET member
          BluetoothDevice mBassMemberDevice = getAnyBassConnectedDevice(setId);
          final Bundle args = new Bundle();

          args.putString(BluetoothAssistanceScanDetail.KEY_DEVICE_ADDRESS,
                  mBassMemberDevice.getAddress());
          args.putShort(BluetoothAssistanceScanDetail.KEY_GROUP_OP,
                  (short)1);

         new SubSettingLauncher(mContext)
                 .setDestination(BluetoothAssistanceScanDetail.class.getName())
                 .setArguments(args)
                 .setTitleRes(R.string.bluetooth_search_broadcasters)
                 .setSourceMetricsCategory(SettingsEnums.BLUETOOTH_DEVICE_PICKER)
                  .launch();

    }


    boolean connectGroup(int setId) {
        if (isValid()) {
            return mCsipClientProfile.connectGroup(setId);
        }
        return false;
    }

    boolean disconnectGroup(int setId) {
        if (isValid()) {
            return mCsipClientProfile.disconnectGroup(setId);
        }
        return false;
    }

    boolean forgetGroup(int setId) {
        if (isValid()) {
            return mCsipClientProfile.forgetGroup(setId);
        }
        return false;
    }

    boolean isSetDiscoveryInProgress(int setId) {
        if (!isValid()) {
            return false;
        }
        return mCsipClientProfile.isSetDiscoveryInProgress(setId);
    }

    boolean startSetDiscovery(int setId) {
        if (!isValid()) {
            return false;
        }
        boolean isDiscovering= mCsipClientProfile.isSetDiscoveryInProgress(setId);
        if (D) {
            Log.d(TAG, "startSetDiscovery " + setId + "isDiscovering " + isDiscovering);
        }
        if (!isDiscovering) {
            mCsipClientProfile.startSetDiscovery(setId);
            return true;
        }
        return false;
    }

    boolean stopSetDiscovery(int setId) {
        if (!isValid()) {
            return false;
        }
        boolean isDiscovering = mCsipClientProfile.isSetDiscoveryInProgress(setId);
        if (D) {
            Log.d(TAG, "stopSetDiscovery " + setId + "isDiscovering " + isDiscovering);
        }
        if (isDiscovering) {
            mCsipClientProfile.stopSetDiscovery(setId);
            return true;
        }
        return false;
    }

    int getCoordinatedSetSize(int setId) {
        int size = INVALID_SIZE;
        if (isValid()) {
            mCoordinatedSet = mCsipClientProfile.getCoordinatedSet(setId);
            if (mCoordinatedSet != null) {
                size = mCoordinatedSet.getCoordinatedSetSize();
            }
        }
        if (D) {
            Log.d(TAG, "getCoordinatedSetSize size " + size);
        }
        return size;
    }

    public boolean isHidePCGGroups() {
        boolean isHide = true;
        List<BluetoothDevice> bluetoothDevices =
                BluetoothAdapter.getDefaultAdapter().getMostRecentlyConnectedDevices();
        if (bluetoothDevices != null && bluetoothDevices.size() > 0) {
            for (BluetoothDevice device : bluetoothDevices) {
                CachedBluetoothDevice cachedDevice = mCacheDeviceNamanger.findDevice(device);
                if (cachedDevice != null && isGroupDeviceBondedOnly(cachedDevice)) {
                    isHide = false;
                    break;
                }
            }
        } else {
            isHide = true;
        }
        if (D) {
            Log.d(TAG, "isHidePCGGroups "+isHide);
        }
        return isHide;
    }

    boolean isHideGroupOptions(int setId) {
        boolean isHide = true;
        Collection<CachedBluetoothDevice> cachedDevices =
                mCacheDeviceNamanger.getCachedDevicesCopy();
        if (cachedDevices != null && cachedDevices.size() > 0) {
            for (CachedBluetoothDevice cachedDevice : cachedDevices) {
                if (cachedDevice != null && isGroupDeviceBonded(cachedDevice)
                    && isSetIdMatch(cachedDevice, setId)) {
                    isHide = false;
                    break;
                }
            }
        } else {
            isHide = true;
        }
        if (D) {
            Log.d(TAG, "isHideGroupOptions "+isHide);
        }
        return isHide;
    }

    private boolean isGroupDeviceBondedOnly(CachedBluetoothDevice cachedDevice) {
        if (cachedDevice.getBondState() == BluetoothDevice.BOND_BONDED
            && !cachedDevice.isConnected() && isGroupDevice(cachedDevice)) {
            return true;
        } else {
            return false;
        }
    }

    private boolean isSetIdMatch(CachedBluetoothDevice cachedDevice, int setId) {
        return setId == getSetId(cachedDevice);
    }

    private boolean isGroupDeviceBonded(CachedBluetoothDevice cachedDevice) {
        if (cachedDevice.getBondState() == BluetoothDevice.BOND_BONDED
            && isGroupDevice(cachedDevice)) {
            return true;
        } else {
            return false;
        }
    }

    private void loge(String msg) {
        Log.e(TAG, msg);
    }

    private boolean isValid() {
        if (mCsipClientProfile == null) {
            LocalBluetoothProfileManager profilemanager =
                    Utils.getLocalBtManager(mCtx).getProfileManager();
            mCsipClientProfile = profilemanager.getCsipClientProfile();
        }
        return (mCsipClientProfile == null) ? false : true;
    }

    private void isCsipEnabled() {
        try {
            mIsCsipEnabled = SystemProperties.getBoolean(PROPERTY_CSIP, true /*change to false*/);
        } catch (Exception e) {
            mIsCsipEnabled = false;
        }
    }

    boolean isUpdate(int setId, CachedBluetoothDevice cachedDevice) {
        return (isGroupDevice(cachedDevice) && setId == getSetId(cachedDevice));
    }

    boolean addDevice(ArrayList<CachedBluetoothDevice> deviceList, int setId,
            CachedBluetoothDevice cachedDevice) {
        boolean add = true;
        boolean isAdded = false;
        if (isUpdate(setId, cachedDevice)) {
            for (CachedBluetoothDevice device : deviceList) {
                if (device.getAddress().equals(cachedDevice.getAddress())) {
                    add = false;
                    break;
                }
            }
            if (add) {
                isAdded = deviceList.add(cachedDevice);
            }
        }
        if (D) {
            Log.d(TAG, "addDevice cachedDevice " + cachedDevice + " name " +
                cachedDevice.getName() + " is added " + isAdded);
        }
        return add;
    }

    boolean removeDevice(ArrayList<CachedBluetoothDevice> deviceList, int setId,
            CachedBluetoothDevice cachedDevice) {
        boolean remove = false;
        boolean isremoved = false;
        CachedBluetoothDevice removedDevice = null ;
        if (isUpdate(setId, cachedDevice)) {
            for (CachedBluetoothDevice device : deviceList) {
                if (device.getAddress().equals(cachedDevice.getAddress())) {
                    remove = true;
                    removedDevice = device;
                    break;
                }
            }
            if (remove) {
                isremoved = deviceList.remove(removedDevice);
            }
        }
        if (D) {
            Log.d(TAG, "removeDevice cachedDevice " + cachedDevice + " name " +
                    cachedDevice.getName() + " isremoved " + isremoved);
        }
        return remove;
    }
}
