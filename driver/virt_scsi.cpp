///By Fanxiushu 2013-08-04

#include "vdisk.h"

UCHAR InvalidCmdError(PSCSI_REQUEST_BLOCK PSrb) 
{

    if(PSrb->SenseInfoBuffer && PSrb->SenseInfoBufferLength) {
        PSENSE_DATA pSense = (PSENSE_DATA) PSrb->SenseInfoBuffer;
        RtlZeroMemory(pSense,PSrb->SenseInfoBufferLength);
        pSense->ErrorCode = 0x70;
        pSense->Valid = 0;
        pSense->SenseKey = SCSI_SENSE_ILLEGAL_REQUEST;
        pSense->AdditionalSenseLength = 0x15;
        pSense->AdditionalSenseCode = SCSI_ADSENSE_ILLEGAL_COMMAND;
        pSense->AdditionalSenseCodeQualifier = 0;
        PSrb->ScsiStatus = SCSISTAT_CHECK_CONDITION;
        PSrb->SrbStatus = SRB_STATUS_AUTOSENSE_VALID | SRB_STATUS_ERROR;
    } else {
        
        PSrb->SrbStatus = SRB_STATUS_ERROR;
    }
    //
    // Set this to 0 to indicate that no data was transfered because
    // of the error.
    //
    PSrb->DataTransferLength = 0;

    return PSrb->SrbStatus;
}

BOOLEAN VirtIoControl( PVOID pDevExt , PSCSI_REQUEST_BLOCK  pSrb)
{
	PSRB_IO_CONTROL pIoCtl = (PSRB_IO_CONTROL)(pSrb->DataBuffer); // user-mode IOCTL

	////complete srb
	pSrb->SrbStatus = SRB_STATUS_INVALID_REQUEST; 
	CompleteSrb( pDevExt, pSrb ); 

	return TRUE;
}


///  SCSIOP_XXXX
//SCSIOP_INQUIRY

static UCHAR Inquiry( adapter_t* adapter, vdisk_t* disk, PSCSI_REQUEST_BLOCK pSrb)
{

	////
	if(pSrb->Cdb[1] & CDB_INQUIRY_EVPD)
	{
		DPT("\tInquiry..not support evpd\n");
		return InvalidCmdError(pSrb);
		
	}

	PINQUIRYDATA pInquiryData = (PINQUIRYDATA)pSrb->DataBuffer;
	
	pInquiryData->DeviceType = DIRECT_ACCESS_DEVICE;       //
	pInquiryData->DeviceTypeQualifier = DEVICE_CONNECTED;

	pInquiryData->DeviceTypeModifier = 0;
	pInquiryData->RemovableMedia = FALSE;
	pInquiryData->ResponseDataFormat = 2;
	pInquiryData->Versions = 2; //SCSI-2
	pInquiryData->AdditionalLength = sizeof(INQUIRYDATA) - 5;

	RtlMoveMemory( pInquiryData->VendorId,disk->disk_name, 8 );

	RtlMoveMemory(pInquiryData->ProductId,"FanXiushu VDISK ",16);

	RtlMoveMemory(pInquiryData->ProductRevisionLevel,"1010",4);

	DPT("\tInquiry...succeeded(target-lun)=(%d,%d)\n",pSrb->TargetId,pSrb->Lun);

	return SRB_STATUS_SUCCESS;
}
static UCHAR ReadCaps(adapter_t* adapter, vdisk_t* disk, PSCSI_REQUEST_BLOCK pSrb)
{

	PREAD_CAPACITY_DATA pReadCapsData = (PREAD_CAPACITY_DATA)pSrb->DataBuffer;

	ULONG ulValue = (ULONG)( disk->disk_size.QuadPart/disk->block_size - 1 ); ///

	REVERSE_LONG(&ulValue);
	pReadCapsData->LogicalBlockAddress = ulValue;

	ulValue = disk->block_size; ///
	REVERSE_LONG(&ulValue);
	pReadCapsData->BytesPerBlock = ulValue;

	return SRB_STATUS_SUCCESS;
}
///////
BOOLEAN VirtExecuteScsiMain( PVOID pDevExt , PSCSI_REQUEST_BLOCK  pSrb)
{
//	DPT("EXECUTE SCSI: OP=0x%X; PathId=%d,TargedId=%d,LunId=%d\n", (UCHAR)pSrb->Cdb[0], pSrb->PathId,pSrb->TargetId, pSrb->Lun );

	PCDB cdb = (PCDB) &pSrb->Cdb[0];
	UCHAR status = SRB_STATUS_INVALID_REQUEST;
	adapter_t* adapter = (adapter_t*)pDevExt; 

	///
	vdisk_t* disk = find_vdisk_device( adapter, pSrb->PathId, pSrb->TargetId, pSrb->Lun); 
	if( !disk ){ //没有这个设备
		pSrb->SrbStatus = SRB_STATUS_NO_DEVICE; 
		CompleteSrb( pDevExt, pSrb);
		DPT("---- POSITION: PathId=%d,TargedId=%d,LunId=%d; No Disk.\n", pSrb->PathId, pSrb->TargetId, pSrb->Lun );
		return TRUE;
	}
	////

	switch( pSrb->Cdb[0])
	{
	case SCSIOP_TEST_UNIT_READY:
	case SCSIOP_SYNCHRONIZE_CACHE:
	case SCSIOP_START_STOP_UNIT:
	case SCSIOP_VERIFY:
		status = SRB_STATUS_SUCCESS;
		break;

	case SCSIOP_INQUIRY:
		status = Inquiry( adapter, disk, pSrb ); 
		break;
	case SCSIOP_READ_CAPACITY:
		status = ReadCaps( adapter, disk , pSrb ); 
		break;

	case SCSIOP_READ:
	case SCSIOP_WRITE:
		disk->user_intf.execute_scsi_srb( disk, pSrb );
		InterlockedDecrement( &disk->CountofOutStandSrbIO ); //
		obj_deref( disk ); //减少计数
		return TRUE; //读和写直接交给用户接口处理
		//////////////////////////////
	case SCSIOP_MODE_SENSE:
		break;
		///
	default:
		DPT("");
		break;
	}

	pSrb->SrbStatus = status;
	CompleteSrb( pDevExt, pSrb ); 

	InterlockedDecrement( &disk->CountofOutStandSrbIO ) ;// 
	obj_deref( disk ); //减少引用
	////
	return TRUE;
}

