 /*
 * Copyright (c) 2020, The Linux Foundation. All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are
 * met:
 *    * Redistributions of source code must retain the above copyright
 *      notice, this list of conditions and the following disclaimer.
 *    * Redistributions in binary form must reproduce the above
 *      copyright notice, this list of conditions and the following
 *      disclaimer in the documentation and/or other materials provided
 *      with the distribution.
 *    * Neither the name of The Linux Foundation nor the names of its
 *      contributors may be used to endorse or promote products derived
 *      from this software without specific prior written permission.
 *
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

import android.bluetooth.BluetoothAdapter;
import android.bluetooth.BluetoothDevice;
import android.bluetooth.IBluetoothGatt;
import android.bluetooth.IBluetoothManager;
import java.lang.annotation.RetentionPolicy;
import java.lang.annotation.Retention;
import android.annotation.IntDef;
import android.compat.annotation.UnsupportedAppUsage;

import android.os.Parcel;
import android.os.Parcelable;
import android.os.Handler;
import android.os.Looper;
import android.os.RemoteException;
import android.util.Log;
import java.util.Objects;
import android.util.Log;
import java.util.List;
import java.util.ArrayList;
import java.util.IdentityHashMap;
import java.util.Map;

/**
 * This class provides methods to get various information of Broadcast
 * source information stored in remote. Users can call get/set methods
 * enquire the required information
 *
 * <p>This also acts as general data structure for updating the Broadcast
 * source information
 * This class is used to input the User provided data for below operations
 * {@link BleBroadcastAudioScanAssistManager#addBroadcastSource},
 * {@link BleBroadcastAudioScanAssistManager#updateBroadcastSource} and
 * {@link BleBroadcastAudioScanAssistManager#setBroadcastCode}
 *
 * <p>This is also used to pack all Broadcast source information as part of {@link #ACTION_BROADCAST_RECEIVER_STATE}
 * Intent. User can retrive the {@link BleBroadcastSourceInfo} using {@link BleBroadcastSourceInfo#EXTRA_RECEIVER_STATE}
 * extra field
 * @hide
 */
public final class BleBroadcastSourceInfo implements Parcelable {

    private static final String TAG = "BleBroadcastSourceInfo";
    private static final boolean BASS_DBG = true;

    /** @hide
     * @deprecated
     */
    @Deprecated
    @IntDef(prefix = "BROADCAST_ASSIST_ADDRESS_TYPE_", value = {
           BROADCAST_ASSIST_ADDRESS_TYPE_PUBLIC,
           BROADCAST_ASSIST_ADDRESS_TYPE_RANDAM
    })
    @Retention(RetentionPolicy.SOURCE)
    public @interface BroadcastAssistAddressType {}

    /**
     * Address Type of the LE Broadcast Audio Source Device
     * Specifies whether LE Broadcast Audio Source device using public PR
     * random address for the LE Audio broadcasts
     *
     * @deprecated
     */
    @Deprecated
    public static final int BROADCAST_ASSIST_ADDRESS_TYPE_PUBLIC = 0;
    /**
     * Address Type of the LE Broadcast Audio Source Device
     * Specifies whether LE Broadcast Audio Source device using public PR
     * random address for the LE Audio broadcasts
     *
     * @deprecated
     */
    @Deprecated
    public static final int BROADCAST_ASSIST_ADDRESS_TYPE_RANDAM = 1;
     /**
     * Address Type of the LE Broadcast Audio Source Device
     * Specifies whether LE Broadcast Audio Source device using public PR
     * random address for the LE Audio broadcasts
     *
     * @deprecated
     */
    @Deprecated
    public static final int BROADCAST_ASSIST_ADDRESS_TYPE_INVALID = 0xFFFF;

    /** @hide */
    @IntDef(prefix = "BROADCAST_ASSIST_PA_SYNC_STATE_", value = {
           BROADCAST_ASSIST_PA_SYNC_STATE_IDLE,
           BROADCAST_ASSIST_PA_SYNC_STATE_SYNCINFO_REQ,
           BROADCAST_ASSIST_PA_SYNC_STATE_IN_SYNC,
           BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_FAIL,
           BROADCAST_ASSIST_PA_SYNC_STATE_NO_PAST
    })
    @Retention(RetentionPolicy.SOURCE)
    public @interface BroadcastAssistMetadataSyncState {}

    /**
     * Meta data Sync State
     * Broadcast receiver sync state w.r.t PA. State IDLE specifies that broadcast
     * receiver is not able to sync the Metada/PA
     */
    public static final int BROADCAST_ASSIST_PA_SYNC_STATE_IDLE = 0;
    /**
     * Meta data Sync State
     * Broadcast receiver sync state w.r.t PA. State SYNCINFO REQ specifies that broadcast
     * receiver requesting for SYNCINFO from the Scan Offloader to synchronie
     * to Metadata/PA
     */
    public static final int BROADCAST_ASSIST_PA_SYNC_STATE_SYNCINFO_REQ = 1;
    /**
     * Meta data Sync State
     * Broadcast receiver sync state w.r.t PA. State INSYNC specifies that broadcast
     * receiver in sync with to Metadata/PA.
     */
    public static final int BROADCAST_ASSIST_PA_SYNC_STATE_IN_SYNC = 2;
    /**
     * Meta data Sync State
     * Broadcast receiver sync state w.r.t PA. State INSYNC specifies that broadcast
     * receiver is failed to sync with Metadata/PA.
     */
    public static final int BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_FAIL = 3;
    /**
     * Meta data Sync State
     * Broadcast receiver sync state w.r.t PA. State SYNC NOPAST denotes that broadcast
     * receiver needs PAST procedure to sync with Metadata.
     */
    public static final int BROADCAST_ASSIST_PA_SYNC_STATE_NO_PAST = 4;
    /**
     * Meta data Sync State
     * Broadcast receiver sync state w.r.t PA. State SYNC NOPAST denotes that broadcast
     * receiver needs PAST procedure to sync with Metadata.
     */
    public static final int BROADCAST_ASSIST_PA_SYNC_STATE_INVALID = 0xFFFF;

    /** @hide */
    @IntDef(prefix = "BROADCAST_ASSIST_AUDIO_SYNC_STATE_", value = {
           BROADCAST_ASSIST_AUDIO_SYNC_STATE_NOT_SYNCHRONIZED,
           BROADCAST_ASSIST_AUDIO_SYNC_STATE_SYNCHRONIZED
    })
    @Retention(RetentionPolicy.SOURCE)
    public @interface BroadcastAssistAudioSyncState {}

    /**
     * Broadcast Audio stream Sync State
     * Broadcast receiver sync state w.r.t Broadcast Audio stream BIS. denotes
     * receiver is not synchronized to LE Audio BIS
     */
    public static final int BROADCAST_ASSIST_AUDIO_SYNC_STATE_NOT_SYNCHRONIZED = 0;
    /**
     * Broadcast Audio stream Sync State
     * Broadcast receiver sync state w.r.t Broadcast Audio stream BIS. denotes
     * receiver is not synchronized to LE Audio BIS
     */
    public static final int BROADCAST_ASSIST_AUDIO_SYNC_STATE_SYNCHRONIZED = 1;
    /**
     * Broadcast Audio stream Sync State
     * Broadcast receiver sync state w.r.t Broadcast Audio stream BIS. denotes
     * receiver is not synchronized to LE Audio BIS
     */
    public static final int BROADCAST_ASSIST_AUDIO_SYNC_STATE_INVALID = 0xFFFF;


    /** @hide */
    @IntDef(prefix = "BROADCAST_ASSIST_ENC_STATE_", value = {
           BROADCAST_ASSIST_ENC_STATE_UNENCRYPTED,
           BROADCAST_ASSIST_ENC_STATE_PIN_NEEDED,
           BROADCAST_ASSIST_ENC_STATE_DECRYPTING
    })
    @Retention(RetentionPolicy.SOURCE)
    public @interface BroadcastAssistEncryptionState {}
   /**
    * Encryption Status at the LE Audio broadcast receiver side
    * UNENCRYPTED denoted that broadcast receiver is in sync with an uncrypted
    * broadcasted audio
    */
    public static final int BROADCAST_ASSIST_ENC_STATE_UNENCRYPTED = 0;
   /**
    * Encryption Status at the LE Audio broadcast receiver side
    * PIN_NEEDED denote that the Broadcast receiver needs broadcast PIN
    * to sync and listen to Broadcasted Audio
    */
    public static final int BROADCAST_ASSIST_ENC_STATE_PIN_NEEDED = 1;
   /**
     * Encryption Status at the LE Audio broadcast receiver side
     * state DECRYPTING denote that the Broadcast receiver is able to decrypt
     * and listen to the Broadcasted Audio
     */
    public static final int BROADCAST_ASSIST_ENC_STATE_DECRYPTING = 2;
   /**
     * Encryption Status at the LE Audio broadcast receiver side
     * state DECRYPTING denote that the Broadcast receiver is able to decrypt
     * and listen to the Broadcasted Audio
     */
    public static final int BROADCAST_ASSIST_ENC_STATE_INVALID = 0xFFFF;

    /*
     * Invalid Broadcast source Information Id
     */
    public static final byte BROADCAST_ASSIST_INVALID_SOURCE_ID = (byte)0x00;
    /**
     * Used as an int extra field in {@link BleBroadcastAudioScanAssistManager#ACTION_BROADCAST_RECEIVER_STATE}
     * intent notifys the Broadcast Source Information to Application layer
     *
     * <p> Source Info object can be extracted using this extra field at Application layer
     *
     * This is used to read the {@link BleBroadcastSourceInfo } parcelable object
     * @hide
     */
    public static final String EXTRA_SOURCE_INFO = "android.bluetooth.device.extra.SOURCE_INFO";
    /**
     * Used as an int extra field in {@link BleBroadcastAudioScanAssistManager#ACTION_BROADCAST_RECEIVER_STATE}
     * intent Broadcast Source Information to Application layer
     *
     * <p> Index of the Source Info object can be extracted using this extra field at Application layer
     *
     * This is used to read the {@link BleBroadcastSourceInfo } parcelable object
     * @hide
     */
    public static final String EXTRA_SOURCE_INFO_INDEX = "android.bluetooth.device.extra.SOURCE_INFO_INDEX";
    /**
     * Used as an int extra field in {@link BleBroadcastAudioScanAssistManager#ACTION_BROADCAST_RECEIVER_STATE}
     * intent notifys the Broadcast Source Information to Application layer
     *
     * <p> Maximm number of the Broadcast Source Information that given broadcast receiver can hold, can be extracted using
     * this extra field at Application layer
     *
     * @hide
     */
    public static final String EXTRA_MAX_NUM_SOURCE_INFOS = "android.bluetooth.device.extra.MAX_NUM_SOURCE_INFOS";
    private byte mSourceId;
    private @BroadcastAssistAddressType int mSourceAddressType;
    private BluetoothDevice mSourceDevice;
    private byte mSourceAdvSid;
    private @BroadcastAssistMetadataSyncState int mMetaDataSyncState;
    private @BroadcastAssistAudioSyncState int mAudioSyncState;
    private int mAudioBisIndex;
    private @BroadcastAssistEncryptionState int mEncyptionStatus;
    private byte mMetadataLength;
    private byte[] mMetadata;
    private String mBroadcastCode;
    private static final int BIS_NO_PREF = 0xFFFFFFFF;

    /**
     * Constructor to create an Empty object of {@link BleBroadcastSourceInfo } with given source Id,
     * which contains, Broadcast reciever state information for Broadcast Assistant Usecases.
     *
     * This is mainly used to represent the Empty Broadcast source entries
     *
     *  @param sourceId Source Id for this broadcast source info object
     *
     *  @deprecated
     *  @hide
     */
    @Deprecated
    public BleBroadcastSourceInfo (byte sourceId) {
       mSourceId = sourceId;
       mMetaDataSyncState = BROADCAST_ASSIST_PA_SYNC_STATE_INVALID;
       mAudioSyncState = BROADCAST_ASSIST_AUDIO_SYNC_STATE_INVALID;
       mSourceAddressType = BROADCAST_ASSIST_ADDRESS_TYPE_INVALID;
       mSourceDevice = null;
       mSourceAdvSid = (byte)0x00;
       mAudioBisIndex = 0;
       mMetadataLength = (byte)0;
       mMetadata = null;
       mEncyptionStatus = BROADCAST_ASSIST_ENC_STATE_INVALID;
       mBroadcastCode = null;
    }
    /**
     * Constructor to create an object of {@link BleBroadcastSourceInfo } which contains
     * Broadcast reciever state information for Broadcast Assistant Usecases.
     * This is  mainly used for input purpose of {@link BleBroadcastAudioScanAssistManager#addBroadcastSource}
     * operation
     *
     *  @param audioSource BluetoothDevice object whcih is selected as Broadcast source
     *  @param advSid advertising Sid of the Broadcast source device for which reciever synchronized with.
     *  @param addressType type of address. This can be be one of {@link #BROADCAST_ASSIST_ADDRESS_TYPE_PUBLIC} or
     *                                              {@link #BROADCAST_ASSIST_ADDRESS_TYPE_RANDOM}
     *  @param metadataSyncState sync status of metadata at the receiver side from this Broadcast source. This can
     *                           be one of {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IDLE}, {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNCINFO_REQ},
     *                           {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IN_SYNC},
     *                           {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_FAIL} OR  {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_NO_PAST}
     *  @param audioSyncState Audio sync status of metadata at the receiver side from this broadcast source. This can be
     *                        one of {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_NOT_SYNCHRONIZED} OR
     *                        {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_SYNCHRONIZED}
     *  @param audioBisIndex Audio BIS index for what Broadcast reciever synchronized with
     *  @param metadataLength Length of the  metadata field
     *  @prama metadata metadata information about the type Broadcast information being synchronized at receiver side
     *
     *
     *  @hide
     */
    /*package*/ BleBroadcastSourceInfo (BluetoothDevice audioSource,
                            byte advSid,
                            @BroadcastAssistAddressType int addressType,
                            @BroadcastAssistMetadataSyncState int metadataSyncstate,
                            @BroadcastAssistAudioSyncState int audioSyncstate,
                            List<BleBroadcastSourceChannel> selectedBISIndicies,
                            byte metadataLength,
                            byte[] metadata
                            ) {
       mMetaDataSyncState =  metadataSyncstate;
       mAudioSyncState = audioSyncstate;
       mSourceAddressType = addressType;
       mSourceDevice = audioSource;
       mSourceAdvSid = advSid;
       if (selectedBISIndicies == null) {
           mAudioBisIndex = BIS_NO_PREF;
       } else {
           for (int i=0; i<selectedBISIndicies.size(); i++) {
             if (selectedBISIndicies.get(i).getStatus() == true) {
                 mAudioBisIndex = mAudioBisIndex | (1<<selectedBISIndicies.get(i).getIndex());
                 BASS_Debug(TAG, "index" + selectedBISIndicies.get(i).getIndex() + "is set");
             }
         }
       }
       BASS_Debug(TAG, "mAudioBisIndex" + mAudioBisIndex);
       mMetadataLength = metadataLength;
       if (mMetadataLength != 0 && metadata != null) {
           mMetadata = new byte[mMetadataLength];
           System.arraycopy(metadata, 0, mMetadata, 0, metadata.length);
       }

       //not valid info
       mSourceId = BROADCAST_ASSIST_INVALID_SOURCE_ID;
       mEncyptionStatus = BROADCAST_ASSIST_ENC_STATE_INVALID;
       mBroadcastCode = null;
    }

    /**
     * Constructor override  to create an object of {@link BleBroadcastSourceInfo } which contains
     * Broadcast reciever state information for Broadcast Assistant Usecases.
     *
     * This is mainly used for output purpose to create an object from the receiver state information
     * read from the remote BASS server. This will be packed and broadcasted as an Intent using
     * {@link #ACTION_BROADCAST_RECEIVER_STATE}
     *
     *  @param audioSource BluetoothDevice object whcih is selected as Broadcast source
     *  @param sourceId Source Id for this broadcast source info object
     *  @param advSid advertising Sid of the Broadcast source device for which reciever synchronized with
     *  @param addressType type of address. This can be be one of {@link #BLE_ASSIST_ADDRESS_TYPE_PUBLIC} or
     *                                              {@link #BLE_ASSIST_ADDRESS_TYPE_RANDOM}
     *  @param metadataSyncState sync status of metadata at the receiver side from this Broadcast source. This can
     *                           be one of {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IDLE}, {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNCINFO_REQ},
     *                           {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IN_SYNC},
     *                           {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_FAIL} OR  {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_NO_PAST}
     *  @param audioSyncState Audio sync status of metadata at the receiver side from this broadcast source. This can be
     *                        one of {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_NOT_SYNCHRONIZED} OR
     *                        {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_SYNCHRONIZED}
     *  @param encryptionStatus Encryotion state at Broadcast receiver. This can be one of {@link #BROADCAST_ASSIST_ENC_STATE_UNENCRYPTED},
                                {@link #BROADCAST_ASSIST_ENC_STATE_PIN_NEEDED} OR {@link #BROADCAST_ASSIST_ENC_STATE_DECRYPTING}
     *  @param audioBisIndex Audio BIS index for what Broadcast reciever synchronized with
     *  @param metadataLength Length of the  metadata field
     *  @prama metadata metadata information about the type Broadcast information being synchronized at receiver side
     *
     *
     *  @deprecated
     *  @hide
     */
    @Deprecated
    public BleBroadcastSourceInfo (BluetoothDevice audioSource,
                            byte sourceId,
                            byte advSid,
                            @BroadcastAssistAddressType int addressType,
                            @BroadcastAssistMetadataSyncState int metadataSyncstate,
                            @BroadcastAssistAudioSyncState int audioSyncstate,
                            List<BleBroadcastSourceChannel> selectedBISIndicies,
                            @BroadcastAssistEncryptionState int encryptionStatus,
                            byte metadataLength,
                            byte[] metadata
                            ) {
       mSourceId = sourceId;
       mMetaDataSyncState =  metadataSyncstate;
       mAudioSyncState = audioSyncstate;
       mEncyptionStatus = encryptionStatus;
       mSourceAddressType = addressType;
       mSourceDevice = audioSource;
       mSourceAdvSid = advSid;
       if (selectedBISIndicies == null) {
           mAudioBisIndex = BIS_NO_PREF;
       } else {
           for (int i=0; i<selectedBISIndicies.size(); i++) {
               if (selectedBISIndicies.get(i).getStatus() == true) {
                   mAudioBisIndex = mAudioBisIndex | (1<<selectedBISIndicies.get(i).getIndex());
                   BASS_Debug(TAG, "index" + selectedBISIndicies.get(i).getIndex() + "is set");
               }
           }
       }
       BASS_Debug(TAG, "mAudioBisIndex" + mAudioBisIndex);
       mMetadataLength = metadataLength;
       if (mMetadataLength != 0 && metadata != null) {
           mMetadata = new byte[mMetadataLength];
           System.arraycopy(metadata, 0, mMetadata, 0, metadata.length);
       }
    }

    /**
     * Constructor override  to create an object of {@link BleBroadcastSourceInfo } which contains
     * Broadcast reciever state information for Broadcast Assistant Usecases.
     *
     * This is mainly used for output purpose to create an object from the receiver state information
     * read from the remote BASS server. This will be packed and broadcasted as an Intent using
     * {@link #ACTION_BROADCAST_RECEIVER_STATE}
     *
     *  @param audioSource BluetoothDevice object whcih is selected as Broadcast source
     *  @param advSid advertising Sid of the Broadcast source device for which reciever synchronized with
     *  @param addressType type of address. This can be be one of {@link #BLE_ASSIST_ADDRESS_TYPE_PUBLIC} or
     *                                              {@link #BLE_ASSIST_ADDRESS_TYPE_RANDOM}
     *  @param metadataSyncState sync status of metadata at the receiver side from this Broadcast source. This can
     *                           be one of {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IDLE}, {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNCINFO_REQ},
     *                           {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IN_SYNC},
     *                           {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_FAIL} OR  {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_NO_PAST}
     *  @param audioSyncState Audio sync status of metadata at the receiver side from this broadcast source. This can be
     *                        one of {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_NOT_SYNCHRONIZED} OR
     *                        {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_SYNCHRONIZED}
     *  @param encryptionStatus Encryotion state at Broadcast receiver. This can be one of {@link #BROADCAST_ASSIST_ENC_STATE_UNENCRYPTED},
     *                          {@link #BROADCAST_ASSIST_ENC_STATE_PIN_NEEDED} OR {@link #BROADCAST_ASSIST_ENC_STATE_DECRYPTING}
     *  @param audioBisIndex Audio BIS index for what Broadcast reciever synchronized with
     *  @param metadataLength Length of the  metadata field
     *  @prama metadata metadata information about the type Broadcast information being synchronized at receiver side
     *  @param broadcastCode Numeric Character String maximum of 16 characters in length, which serves as broadcast PIN code
     *
     *  @hide
     */
    /*package*/ BleBroadcastSourceInfo (BluetoothDevice device,
                            byte sourceId,
                            byte advSid,
                            @BroadcastAssistAddressType int addressType,
                            @BroadcastAssistMetadataSyncState int metadataSyncstate,
                            @BroadcastAssistAudioSyncState int audioSyncstate,
                            List<BleBroadcastSourceChannel> selectedBISIndicies,
                            @BroadcastAssistEncryptionState int encryptionStatus,
                            byte metadataLength,
                            byte[] metadata,
                            String broadcastCode) {
       mSourceId = sourceId;
       mMetaDataSyncState =  metadataSyncstate;
       mAudioSyncState = audioSyncstate;
       mEncyptionStatus = encryptionStatus;
       mSourceAddressType = addressType;
       mSourceDevice = device;
       mSourceAdvSid = advSid;
       if (selectedBISIndicies == null) {
           mAudioBisIndex = BIS_NO_PREF;
       } else {
           for (int i=0; i<selectedBISIndicies.size(); i++) {
               if (selectedBISIndicies.get(i).getStatus() == true) {
                   mAudioBisIndex = mAudioBisIndex | (1<<selectedBISIndicies.get(i).getIndex());
                   BASS_Debug(TAG, "index" + selectedBISIndicies.get(i).getIndex() + "is set");
               }
           }
       }
       BASS_Debug(TAG, "mAudioBisIndex" + mAudioBisIndex);
       mMetadataLength = metadataLength;
       if (mMetadataLength != 0 && metadata != null) {
           mMetadata = new byte[mMetadataLength];
           System.arraycopy(metadata, 0, mMetadata, 0, metadata.length);
       }
       mBroadcastCode = broadcastCode;
    }

    /*package*/ BleBroadcastSourceInfo (BluetoothDevice device,
                                byte sourceId,
                                byte advSid,
                                @BroadcastAssistAddressType int addressType,
                                @BroadcastAssistMetadataSyncState int metadataSyncstate,
                                @BroadcastAssistAudioSyncState int audioSyncstate,
                                int audioBisIndex,
                                @BroadcastAssistEncryptionState int encryptionStatus,
                                byte metadataLength,
                                byte[] metadata,
                                String broadcastCode) {
           mSourceId = sourceId;
           mMetaDataSyncState =  metadataSyncstate;
           mAudioSyncState = audioSyncstate;
           mEncyptionStatus = encryptionStatus;
           mSourceAddressType = addressType;
           mSourceDevice = device;
           mSourceAdvSid = advSid;
           mAudioBisIndex = audioBisIndex;
           BASS_Debug(TAG, "mAudioBisIndex" + mAudioBisIndex);
           mMetadataLength = metadataLength;
           if (mMetadataLength != 0 && metadata != null) {
               mMetadata = new byte[mMetadataLength];
               System.arraycopy(metadata, 0, mMetadata, 0, metadata.length);
           }
           mBroadcastCode = broadcastCode;
        }

    @Override
    public boolean equals(Object o) {
        if (o instanceof BleBroadcastSourceInfo) {
            BleBroadcastSourceInfo other = (BleBroadcastSourceInfo) o;
            BASS_Debug(TAG, "other>>  " + o.toString());
            BASS_Debug(TAG, "local>>  " + toString());
            return (other.mSourceId == mSourceId
                    && other.mMetaDataSyncState == mMetaDataSyncState
                    && other.mAudioSyncState == mAudioSyncState
                    && other.mSourceAddressType == mSourceAddressType
                    && other.mSourceDevice == mSourceDevice
                    && other.mSourceAdvSid == mSourceAdvSid
                    && other.mEncyptionStatus == mEncyptionStatus
                    && other.mAudioBisIndex == mAudioBisIndex
                    && other.mMetadataLength == mMetadataLength
                    && other.mBroadcastCode == mBroadcastCode
                    );
        }
        return false;
    }

    public boolean isEmptyEntry()  {
        boolean ret = false;
        if (mMetaDataSyncState == (int)BROADCAST_ASSIST_PA_SYNC_STATE_INVALID &&
            mAudioSyncState == (int)BROADCAST_ASSIST_AUDIO_SYNC_STATE_INVALID &&
            mSourceAddressType == (int)BROADCAST_ASSIST_ADDRESS_TYPE_INVALID &&
            mSourceDevice == null &&
            mSourceAdvSid == (byte)0 &&
            mEncyptionStatus == (int)BROADCAST_ASSIST_ENC_STATE_INVALID &&
            mAudioBisIndex == (int)0 &&
            mMetadataLength == (byte)0 &&
            mMetadata == null
            ) {
                ret = true;
            }
        BASS_Debug(TAG, "isEmptyEntry returns: " + ret);
        return ret;
    }

    public boolean matches(BleBroadcastSourceInfo srcInfo) {
        boolean ret = false;
        if (srcInfo == null) {
            ret = false;
        } else {
            if (mSourceDevice == null) {
                if (mSourceAdvSid == srcInfo.getAdvertisingSid() &&
                   mSourceAddressType == srcInfo.getAdvAddressType()) {
                      ret = true;
                }
            } else {
                if (mSourceDevice.equals(srcInfo.getSourceDevice()) &&
                   mSourceAdvSid == srcInfo.getAdvertisingSid() &&
                   mSourceAddressType == srcInfo.getAdvAddressType()) {
                      ret = true;
                }
            }
        }
        BASS_Debug(TAG, "matches returns: " + ret);
        return ret;
    }

    @Override
    public int hashCode() {
        return Objects.hash(mSourceId, mMetaDataSyncState, mAudioSyncState,
                mSourceAddressType, mSourceDevice, mSourceAdvSid,
                mEncyptionStatus, mAudioBisIndex, mMetadataLength,
                mBroadcastCode);
    }

    @Override
    public int describeContents() {
        return 0;
    }
    @Override
    public String toString() {
        return "{BleBroadcastSourceInfo : mSourceId" + mSourceId
               + "sourceDevice: " + mSourceDevice
               + "addressType: " + mSourceAddressType
               + "mSourceAdvSid:" + mSourceAdvSid
               + "mMetaDataSyncState:" + mMetaDataSyncState
               + "mAudioSyncState" + mAudioSyncState
               + "mAudioBisIndex" + mAudioBisIndex
               + "mEncyptionStatus" + mEncyptionStatus
               + "mMetadataLength" + mMetadataLength
               + "mMetadata" + mMetadata
               + "}";
    }

    /**
     * Gets the Source Id of the BleBroadcastSourceInfo Object
     *
     * @return byte representing the Source Id of the Broadcast Source Info Object
     *          {@link #BROADCAST_ASSIST_INVALID_SOURCE_ID} in case if this field is not valid
     * @hide
     */
    public byte getSourceId () {
        return mSourceId;
    }

    /**
     * Sets the Source Id of the BleBroadcastSourceInfo Object
     *
     * @param byte source Id for the BleBroadcastSourceInfo Object
     *
     * @hide
     */
    public void setSourceId (byte sourceId) {
        mSourceId = sourceId;
    }

    /**
     * Sets the Broadcast source device for the BleBroadcastSourceInfo Object
     *
     * @param BluetoothDevice which need to be set as Broadcast source device
     * @hide
     */
    public void setSourceDevice(BluetoothDevice sourceDevice) {
        mSourceDevice = sourceDevice;
    }

    /**
     * Gets the Broadcast source Device object from the BleBroadcastSourceInfo Object
     *
     * @return BluetoothDevice object for Broadcast source device
     * @hide
     */
    public BluetoothDevice getSourceDevice () {
        return mSourceDevice;
    }

    /**
     * Sets the address type of the Broadcast source advertisement for the BleBroadcastSourceInfo Object
     *
     * @param byte addressType, this can be one of {@link #BROADCAST_ASSIST_ADDRESS_TYPE_PUBLIC} OR {@link #BROADCAST_ASSIST_ADDRESS_TYPE_PUBLIC}
     * @hide
     */
     public void setAdvAddressType(int addressType) {
        mSourceAddressType = addressType;
    }

    /**
     * Gets the address type of the Broadcast source advertisement for the BleBroadcastSourceInfo Object
     *
     * @return byte addressType, this can be one of {@link #BROADCAST_ASSIST_ADDRESS_TYPE_PUBLIC} OR {@link #BROADCAST_ASSIST_ADDRESS_TYPE_PUBLIC}
     * @hide
     *
     * @deprecated
     */
    @UnsupportedAppUsage
    @Deprecated
    public int getAdvAddressType () {
        return mSourceAddressType;
    }

    /**
     * Sets the advertising Sid of the Broadcast source advertisement for the BleBroadcastSourceInfo Object
     *
     * @param byte advertising Sid value
     * @hide
     */
    public void setAdvertisingSid(byte advSid) {
        mSourceAdvSid = advSid;
    }

    /**
     * Gets the advertising Sid of the Broadcast source advertisement for the BleBroadcastSourceInfo Object
     *
     * @return byte advertising Sid value
     * @hide
     */
    public byte getAdvertisingSid () {
        return mSourceAdvSid;
    }

    /**
     * Sets the Metadata sync status at the Broadcast receiver side for the BleBroadcastSourceInfo Object
     *
     * @param BroadcastAssistMetadataSyncState representing the state of Meta data sync status. this can be one of
     *                       {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IDLE}, {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNCINFO_REQ},
     *                       {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IN_SYNC},
     *                       {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_FAIL} OR  {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_NO_PAST}
     *
     * @hide
     */
    /*package*/ void setMetadataSyncState(@BroadcastAssistMetadataSyncState int metadataSyncState) {
        mMetaDataSyncState = metadataSyncState;
    }

    /**
     * Gets the Metadata sync status at the Broadcast receiver side from the BleBroadcastSourceInfo Object
     *
     * @return BroadcastAssistMetadataSyncState representing the state of Meta data sync status. this can be one of
     *                       {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IDLE}, {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNCINFO_REQ},
     *                       {@link #BROADCAST_ASSIST_PA_SYNC_STATE_IN_SYNC},
     *                       {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_FAIL} OR  {@link #BROADCAST_ASSIST_PA_SYNC_STATE_SYNC_NO_PAST}
     *
     * @hide
     */
    public  @BroadcastAssistMetadataSyncState int getMetadataSyncState () {
        return mMetaDataSyncState;
    }

    /**
     * Sets the Audio sync status at the Broadcast receiver side for the BleBroadcastSourceInfo Object
     *
     * @param BroadcastAssistAudioSyncState representing the state of Meta data sync status. this can be one of
     *                         {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_NOT_SYNCHRONIZED} OR
     *                        {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_SYNCHRONIZED}
     *
     * @hide
     */
    /*package*/ void setAudioSyncState(@BroadcastAssistAudioSyncState int audioSyncState) {
        mAudioSyncState = audioSyncState;
    }

    /**
     * Gets the Audio sync status at the Broadcast receiver side from the BleBroadcastSourceInfo Object
     *
     * @return BroadcastAssistAudioSyncState representing the state of Meta data sync status. this can be one of
     *                           {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_NOT_SYNCHRONIZED} OR
     *                           {@link #BROADCAST_ASSIST_AUDIO_SYNC_STATE_SYNCHRONIZED}   *
     * @hide
     */
    public @BroadcastAssistAudioSyncState int getAudioSyncState () {
        return mAudioSyncState;
    }

    /**
     * Sets the Encryption status at the Broadcast receiver side for the BleBroadcastSourceInfo Object
     *
     * @param BroadcastAssistEncryptionState  representing the state of Meta data sync status. This can be one of
     *                           {@link #BROADCAST_ASSIST_ENC_STATE_UNENCRYPTED},
     *                           {@link #BROADCAST_ASSIST_ENC_STATE_PIN_NEEDED} OR {@link #BROADCAST_ASSIST_ENC_STATE_DECRYPTING}
     * @hide
     */
    /*package*/ void setEncryptionStatus(@BroadcastAssistEncryptionState int encryptionStatus) {
        mEncyptionStatus = encryptionStatus;
    }

    /**
     * Gets the Audio sync status at the Broadcast receiver side from the BleBroadcastSourceInfo Object
     *
     * @return BroadcastAssistEncryptionState  representing the state of Meta data sync status. This can be one of
     *                           {@link #BROADCAST_ASSIST_ENC_STATE_UNENCRYPTED},
     *                           {@link #BROADCAST_ASSIST_ENC_STATE_PIN_NEEDED} OR {@link #BROADCAST_ASSIST_ENC_STATE_DECRYPTING}
     * @hide
     */
    public @BroadcastAssistEncryptionState int getEncryptionStatus () {
        return mEncyptionStatus;
    }

    /**
     * Sets the Length of metadata to be set as part of the BleBroadcastSourceInfo Object
     *
     * @param byte length of Metadata
     * @hide
     */
    /*package*/ void setMetadataLength(byte length) {
        mMetadataLength = length;
    }


    /**
     * Gets the Length of Metada of the BleBroadcastSourceInfo Object
     *
     * @return byte length of Metadata
     * @hide
     *
     * @deprecated
     */
    @UnsupportedAppUsage
    @Deprecated
    public byte getMetadataLength () {
        return mMetadataLength;
    }


    /**
     * Sets the metadata for BleBroadcastSourceInfo Object
     *
     * @param byte length of Metadata
     * @hide
     */
    /*package*/ void setMetadata(byte[] metadata) {
        mMetadata = metadata;
    }

    /**
     * Gets the metadata from BleBroadcastSourceInfo Object
     *
     * LTV-formatted Metadata for the Broadcast Source
     *
     * @param byte[] byte array containing metadata value
     * @hide
     */
    public byte[] getMetadata () {
        return mMetadata;
    }

    /**
     * Sets the Audio Broadcast channels to which receiver need to be synchronized with,
     * for BleBroadcastSourceInfo Object
     *
     *
     * @param int audioBis Index to which reciever need to be synchronized with
     * @hide
     */
    /*package*/ void setBroadcastChannelsSyncStatus(List<BleBroadcastSourceChannel> selectedBISIndicies) {
        if (selectedBISIndicies == null) {
            //set No preference
            mAudioBisIndex = BIS_NO_PREF;
            return;
        }
        for (int i=0; i<selectedBISIndicies.size(); i++) {
            if (selectedBISIndicies.get(i).getStatus() == true) {
                mAudioBisIndex = mAudioBisIndex | (1<<selectedBISIndicies.get(i).getIndex());
                BASS_Debug(TAG, "index" + selectedBISIndicies.get(i).getIndex() + "is set");
             }
        }
    }
    /**
     * Gets the Broadcast channels index and the sync status from BleBroadcastSourceInfo Object
     * This maps the various broadcast source indicies and sync status of them
     *
     * @param int audio BIS index from the BleBroadcastSourceInfo object
     * @hide
     */
    public List<BleBroadcastSourceChannel> getBroadcastChannelsSyncStatus () {
        if (mAudioBisIndex == 0 || mAudioBisIndex == -1) {
            BASS_Debug(TAG, "Bis index is zero");
            return null;
        }

        List<BleBroadcastSourceChannel> bcastIndicies = new ArrayList<BleBroadcastSourceChannel>();
        int bisIndexValue = mAudioBisIndex;
        int index =0;
        while (bisIndexValue != 0) {
            if ((bisIndexValue&0x01) == 0x01) {
                BleBroadcastSourceChannel bI =
                    new BleBroadcastSourceChannel(index, String.valueOf(index), true);
                bcastIndicies.add(bI);
            }
            bisIndexValue = bisIndexValue>>1;
            index++;
        }

        BASS_Debug(TAG, "returning Bisindicies:" + bcastIndicies);
        return bcastIndicies;
    }

    /*package*/ void setBroadcastCode(String broadcastCode) {
        mBroadcastCode = broadcastCode;
    }

    /**
     * Gets the broadcastCode value from BleBroadcastSourceInfo Object
     *
     * @param String broadcast code from the BleBroadcastSourceInfo object
     * @hide
     *
     * @deprecated
     */
    @UnsupportedAppUsage
    @Deprecated
    public String getBroadcastCode () {
        return mBroadcastCode;
    }

    public static final @android.annotation.NonNull Parcelable.Creator<BleBroadcastSourceInfo> CREATOR =
            new Parcelable.Creator<BleBroadcastSourceInfo>() {
                public BleBroadcastSourceInfo createFromParcel(Parcel in) {

                    BASS_Debug(TAG, "createFromParcel>");
                    final byte sourceId = in.readByte();
                    final int sourceAddressType = in.readInt();
                    final BluetoothDevice sourceDevice = in.readTypedObject(
                             BluetoothDevice.CREATOR);
                    final byte sourceAdvSid = in.readByte();
                    final int metaDataSyncState = in.readInt();
                    final int audioSyncState = in.readInt();
                    BASS_Debug(TAG, "audioSyncState" + audioSyncState);
                    final int audioBisIndex = in.readInt();
                    final int encyptionStatus = in.readInt();
                    final byte metadataLength = in.readByte();
                    byte[] metadata = null;
                    if (metadataLength > 0) {
                        metadata = new byte[metadataLength];
                        in.readByteArray(metadata);
                    }
                    final String broadcastCode = in.readString();

                    BleBroadcastSourceInfo srcInfo = new BleBroadcastSourceInfo(sourceDevice, sourceId, sourceAdvSid,
                            sourceAddressType, metaDataSyncState,audioSyncState, audioBisIndex,
                            encyptionStatus,metadataLength, metadata, broadcastCode);
                    BASS_Debug(TAG, "createFromParcel:" + srcInfo);
                    return srcInfo;
                }

                public BleBroadcastSourceInfo[] newArray(int size) {
                    return new BleBroadcastSourceInfo[size];
                }
            };

    @Override
    public void writeToParcel(Parcel out, int flags) {
        BASS_Debug(TAG, "writeToParcel>");
        out.writeByte(mSourceId);
        out.writeInt(mSourceAddressType);
        out.writeTypedObject(mSourceDevice, 0);
        out.writeByte(mSourceAdvSid);
        out.writeInt(mMetaDataSyncState);
        out.writeInt(mAudioSyncState);
        out.writeInt(mAudioBisIndex);
        out.writeInt(mEncyptionStatus);
        out.writeByte(mMetadataLength);
        if (mMetadataLength > 0) {
            out.writeByteArray(mMetadata);
        }
        out.writeString(mBroadcastCode);
        BASS_Debug(TAG, "writeToParcel:" + toString());
    }

    static void BASS_Debug(String TAG, String msg) {
        if (BASS_DBG) {
           Log.d(TAG, msg);
        }
    }

};

