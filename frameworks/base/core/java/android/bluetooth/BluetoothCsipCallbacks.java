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

import java.util.UUID;
import java.util.List;
/**
 * This abstract class is used to implement {@link BluetoothCsip} callbacks.
 * @hide
 */
public abstract class BluetoothCsipCallbacks {
    /**
     * This Callback gives connection state changed with specific set device.
     *
     * @param state Connection state of the {@link BluetoothProfile}
     * @param device Remote device for which connection state has changed.
     */
    public void onConnectionStateChanged (int state, BluetoothDevice device) {
    }

    /**
     * This callback is given when application is registered with CSIP Profile
     * for CSIP callbacks. This callback is given after BluetoothCsip#registerCsipApp()
     * is called.
     *
     * @param status Status of the csip callback registration.
     * @param appId Identifier of the application for registered csip application.
     */
    public void onCsipAppRegistered(int status, int appId) {
    }

    /**
     * This callback is triggered when a new coordinated set has been identified
     * from one of the connected device. After this callback is received, application
     * can choose to trigger discovery of coordinated set using API
     * BluetoothCsip#startSetDiscovery()
     *
     * @param setId   Identifier of the Coordinated Set.
     * @param device  Remote device with which Coordinated Set is found.
     * @param uuid    UUID of the primary Service for this Coordinated Set.
     */
    public void onNewSetFound (int setId,  BluetoothDevice device, UUID uuid) {
    }

    /**
     * This Callback is triggered when coordinated set discovery is either started/stopped.
     *
     * @param setId     Identifier of the Coordinated Set.
     * @param status    Coordinated Set Discovery status BluetoothCsip#SET_DISCOVERY_STARTED
     *                  or  BluetoothCsip#SET_DISCOVERY_STOPPED.
     * @param reason    Reason for change in the discovery status.
     */
    public void onSetDiscoveryStatusChanged (int setId, int status, int reason) {
    }

    /**
     * This callback is triggered when new set member has been found after set
     * discovery has been started. This callback is given on discovery of every
     * new set member.
     *
     * @param setId   Identifier of the Coordinated Set.
     * @param device  {@link BluetoothDevice} instance of discovered set member.
     */
    public void onSetMemberFound (int setId, BluetoothDevice device) {
    }

    /**
     * This callback is triggered after lock status of the entire set
     * or subset has been changed after the request from application.
     *
     * @param setId     Identifier of the Coordinated Set.
     * @param value     Changed value of the lock.
     * @param status    Status associated with the lock value.
     * @param devices   List of devices for which lock value has been changed.
     */
    public void onLockStatusChanged (int setId, int value, int status,
            List<BluetoothDevice> devices) {
    }

    /**
     * This callback gives lock status of requested set/subset once
     * it is fetched.
     *
     * @param setId       Identifier of the Coordinated Set.
     * @param lockStatus  Value of the Lock.
     */
    public void onLockStatusFetched (int setId, int lockStatus) {
    }

    /**
     * This callback is given to application when lock is available
     * for set member of a given set which was denied earlier by the
     * set member.
     * <p> Lock is considered available when set member sends notification
     * for lock value changed to UNLOCKED. This callback is given to the
     * application which has requested the lock earlier and the request
     * failed as one of the set member had DENIED the lock.
     *
     * @param setId   Identifier of the Coordinated Set.
     * @param device  {@link BluetoothDevice} which is now available for locking.
     */
    public void onLockAvailable (int setId, BluetoothDevice device) {
    }

}