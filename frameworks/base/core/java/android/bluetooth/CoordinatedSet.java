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

import android.os.Parcel;
import android.os.Parcelable;
import android.os.ParcelUuid;

import java.util.Arrays;
import java.util.ArrayList;
import java.util.List;
import java.util.Objects;
import java.util.UUID;

/**
 * Provides Coordinated Set details.
 *
 * {@see BluetoothCsip}
 * @hide
 *
 */

public final class CoordinatedSet implements Parcelable {
    /** Identifier of the Coordinated Set */
    private int mSetId;
    /** Size of the Coordinated Set. */
    private int mSize;
    /** List of all set members {@link BluetoothDevice} */
    private List <BluetoothDevice> mSetMembers = new ArrayList<BluetoothDevice>();
    /** Primary Service UUID which has included required Coordinated Set */
    private final ParcelUuid mIncludingSrvcUUID;
    /** Suggests whether locking operations are supported by this set */
    private final boolean mLockSupport;

    /**
     * Constructor.
     * @hide
     */
    public CoordinatedSet(int setId, int size, List<BluetoothDevice> setMembers,
            ParcelUuid includingSrvcUUID, boolean lockSupport) {
        mSetId = setId;
        mSize = size;
        mSetMembers = setMembers;
        mIncludingSrvcUUID = includingSrvcUUID;
        mLockSupport = lockSupport;
    }

    public CoordinatedSet(Parcel in) {
        mSetId = in.readInt();
        mSize = in.readInt();
        in.readList(mSetMembers, BluetoothDevice.class.getClassLoader());
        mIncludingSrvcUUID = in.readParcelable(ParcelUuid.class.getClassLoader());
        mLockSupport = in.readBoolean();
    }

    /**
     * Used to retrieve identifier of the coordinated set.
     *
     * @return  Identifier of the coordinated set.
     */
    public int getCoordinatedSetId() {
        return mSetId;
    }

    /**
     * Used to know total number set members which are part of this Coordinated Set.
     *
     * @return size of the coordinated set
     */
    public int getCoordinatedSetSize() {
        return mSize;
    }

    /**
     * Indicates total number of set members discovered in Set Discovery procedure.
     *
     * @return total set members discovered in the coordinated set.
     */
    public int getTotalDiscoveredSetMembers() {
        return mSetMembers.size();
    }

    /**
     * Used to fetch set members of the Coordinated Set.
     *
     *@return List of set members {@link BluetoothDevice} in the coordinated set.
     */
    public List<BluetoothDevice> getCoordinatedSetMembers() {
        return mSetMembers;
    }

    /**
     * Suggests primary GATT service which has included this CoordinatedSet Service
     * for this set. If remote device is part of multiple coordinated sets then
     * this uuid return cant be null. If remote device us part of only one coordinated
     * set then this returned parameter can be null.
     *
     *@return UUID of the GATT primary Service which has included this Set.
     */
    public ParcelUuid getIncludingServiceUUID() {
        return mIncludingSrvcUUID;
    }

    /**
     * Suggests whether lock operation is supported by this coordinated set.
     *
     * @return true, if LOCK operation is supported bt this coordinated set.
     * Otherwise, false.
     */
    public boolean isLockSupported() {
        return mLockSupport;
    }

    /**
     * Indicates whether all set members of this Coordinated Set are discovered.
     *
     * @return true, if all set members are discovered. Otherwise, false.
     */
    public boolean isSetDiscoveredCompleted() {
      return (mSize == getTotalDiscoveredSetMembers());
    }

    @Override
    public void writeToParcel(Parcel dest, int flags) {
        dest.writeInt(mSetId);
        dest.writeInt(mSize);
        dest.writeList(mSetMembers);
        dest.writeParcelable(mIncludingSrvcUUID, 0);
        dest.writeBoolean(mLockSupport);
    }

    @Override
    public int describeContents() {
        return 0;
    }

    public static final Parcelable.Creator<CoordinatedSet> CREATOR =
            new Parcelable.Creator<CoordinatedSet>() {
        public CoordinatedSet createFromParcel(Parcel in) {
            return new CoordinatedSet(in);
        }

        public CoordinatedSet[] newArray(int size) {
            return new CoordinatedSet[size];
        }
    };
}
