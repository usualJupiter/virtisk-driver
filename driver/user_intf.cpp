
///By Fanxiushu 2013-08-20

#include "vdisk.h"

static void user_scsi_srb( vdisk_t* disk, PSCSI_REQUEST_BLOCK srb );
static void user_cleanup( vdisk_t* disk );
static void user_close( vdisk_t* disk );

////
NTSTATUS user_intf_init( vdisk_t* disk, create_param_t* param )
{
	NTSTATUS status = STATUS_SUCCESS;

	user_intf_t* user = &disk->user_intf; 
	///
	user->intf_type = param->intf_type; // 磁盘用户接口类型

	user->execute_scsi_srb = user_scsi_srb; 
	user->cleanup = user_cleanup; 
	user->close = user_close; 
	
	user->base_address = NULL;
	////
	if( user->intf_type == INTF_TYPE_MEMORY ){ // memory
		user->base_address = ExAllocatePoolWithTag( NonPagedPool, (ULONG)disk->disk_size.QuadPart, 'FXSD'); //分配分页内存
		if( !user->base_address ){
			status = STATUS_INSUFFICIENT_RESOURCES;
			DPT("memDisk: Allocate Memory Error.\n");
			return status; 
		}
	}
	////
	return status;
}

static void user_cleanup( vdisk_t* disk )
{
	user_intf_t* user = &disk->user_intf;
	
	DPT("user cleanup.\n");
	if( user->base_address ){ 
		ExFreePool( user->base_address ); 
		user->base_address = NULL; 
	}
}

static void user_close( vdisk_t* disk )
{
}

static UCHAR 
srb_check_bound( vdisk_t* disk, PSCSI_REQUEST_BLOCK srb, ULARGE_INTEGER* poff, ULONG* ptrans_len )
{
	UCHAR status = SRB_STATUS_SUCCESS;
	ULARGE_INTEGER off = {0,0};
	ULONG trans_len=0;
	PCDB  cdb = (PCDB)&srb->Cdb[0];

	//获得传输偏移
	REVERSE_BYTES( &off.LowPart, &cdb->CDB10.LogicalBlockByte0 ); //
	off.QuadPart *= disk->block_size; 
	//获得传输长度
	REVERSE_BYTES_SHORT( &trans_len, &cdb->CDB10.TransferBlocksMsb ); 
	trans_len *= disk->block_size; 

	//是否足够空间传输
	if( trans_len < srb->DataTransferLength ){
		DPT("--- trans_len < SRB->DataTransferLength. \n");
		return SRB_STATUS_ABORTED;
	}
//	DPT("trans_len=%d; DataTransferLength=%d\n", trans_len, srb->DataTransferLength );
	trans_len = srb->DataTransferLength; //

	if( off.QuadPart > disk->disk_size.QuadPart ){
		DPT("---Offset > DISK_SIZE.\n");
		return SRB_STATUS_BAD_SRB_BLOCK_LENGTH;
	}
	if( off.QuadPart + (ULONGLONG)trans_len > disk->disk_size.QuadPart ){
		trans_len = (ULONG)( disk->disk_size.QuadPart - off.QuadPart );
	}

	////
	*poff = off; 
	*ptrans_len = trans_len;
	return status;
}

static void user_scsi_srb( vdisk_t* disk, PSCSI_REQUEST_BLOCK srb )
{
	srb->SrbStatus = SRB_STATUS_SUCCESS;
	
	user_intf_t* user = &disk->user_intf;
	ULARGE_INTEGER off;
	ULONG trans_len=0;

	////
	UCHAR srbStatus = srb_check_bound( disk, srb, &off, &trans_len ); 
	if( srbStatus != SRB_STATUS_SUCCESS ){ //获得传输大小和偏移失败
		///
		srb->SrbStatus = srbStatus; //

		CompleteSrb( disk->adapter, srb );
		return ;
	}

	PVOID buffer = GetSrbDataBuffer( disk->adapter, srb ); 
	if( !buffer ){
		DPT("Get DataBuffer Error.\n");

		srb->SrbStatus = SRB_STATUS_TIMEOUT;
		CompleteSrb( disk->adapter, srb ); 
		return ;
	}

	DPT("SCSI_EXECUTE IRQL: %d\n", KeGetCurrentIrql() );
	///
	switch( srb->Cdb[0])
	{
	case SCSIOP_READ:
		if( user->intf_type == INTF_TYPE_MEMORY){
			RtlMoveMemory( buffer, (PUCHAR)user->base_address + off.QuadPart, trans_len ); 
		}
		break;
	case SCSIOP_WRITE:
		if( user->intf_type == INTF_TYPE_MEMORY){
			RtlMoveMemory( (PUCHAR)user->base_address + off.QuadPart, buffer, trans_len ); 
		}
		break;
	}

	CompleteSrb( disk->adapter, srb ); 
}
