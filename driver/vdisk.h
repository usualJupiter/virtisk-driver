///By Fanxiushu 2013-08-03

#pragma once

///
// #define  USE_USERIOCTL            //是否自己创建一个设备处理应用层交互
/////

extern "C"{
#include <wdm.h>

#include <ntddscsi.h>

#ifdef USE_STORPORT
#include <storport.h>
#else
#include <srb.h>
#include <scsi.h>
#endif

}

#define   FILE_DEVICE_VIRTDISK    40001    //定义自定义设备

#include "user_disk.h"

#ifdef DBG
#define DPT   DbgPrint
#else
#define DPT   //
#endif

#define    SECTOR_SIZE                   512      //扇区大小

//////增加引用和减少引用
#define  obj_ref(o) InterlockedIncrement( &(o)->ref_count );
#define  obj_deref(o) \
	if( InterlockedDecrement( &(o)->ref_count) ==0 ){\
	    (o)->obj_free( o ); \
    }


/////////////////////////////////////
ULONG VirtHwFindAdapter(IN PVOID PDevExt,
					   IN PVOID PHwContext,        // Miniport's PDO
					   IN PVOID PBusInformation,   // Miniport's FDO.
#ifdef USE_STORPORT
					   IN PVOID LowerDo, 
#endif
					   IN PCHAR PArgumentString,
					   IN OUT PPORT_CONFIGURATION_INFORMATION PConfigInfo,
					   IN PBOOLEAN PBAgain);

BOOLEAN VirtHwInitialize(PVOID pDevExt);

BOOLEAN VirtHwResetBus(PVOID pDevExt,ULONG PathId);

SCSI_ADAPTER_CONTROL_STATUS 
VirtHwAdapterControl(IN PVOID PDevExt,
                  IN SCSI_ADAPTER_CONTROL_TYPE ControlType,IN PVOID Parameters);
/////stor port
#ifdef USE_STORPORT
VOID VirtHwFreeAdapterResources(IN PVOID pDevExt);
VOID VirtHwProcessServiceRequest(IN PVOID pDevExt, IN PVOID Irp);
#endif

BOOLEAN VirtHwStartIo( PVOID PDevEx , PSCSI_REQUEST_BLOCK  PSrb);
BOOLEAN VirtIoControl( PVOID pDevExt , PSCSI_REQUEST_BLOCK  pSrb);
BOOLEAN VirtExecuteScsiMain( PVOID pDevExt , PSCSI_REQUEST_BLOCK  pSrb);

__forceinline PVOID GetSrbDataBuffer( PVOID pDevExt, PSCSI_REQUEST_BLOCK pSrb)
{
#if USE_STORPORT
	PVOID addr = NULL;
	ULONG st = StorPortGetSystemAddress( pDevExt, pSrb, &addr );
	if( st != STOR_STATUS_SUCCESS){
		DPT("StorPortGetSystemAddress Error<0x%x>\n", st );
		return NULL;
	}
	return addr;
#else
	return pSrb->DataBuffer;
#endif
}
__forceinline VOID  NotifyBusChanged( PVOID pDevExt )
{
#ifdef USE_STORPORT
	StorPortNotification(BusChangeDetected, pDevExt, 0 ); 
#else
	ScsiPortNotification(BusChangeDetected, pDevExt, 0 );
#endif
}
__forceinline PVOID GetLogicalUnit( PVOID pDevExt, UCHAR PathId, UCHAR TargetId, UCHAR Lun)
{
#ifdef USE_STORPORT
	return StorPortGetLogicalUnit( pDevExt, PathId, TargetId, Lun );
#else
	return ScsiPortGetLogicalUnit( pDevExt, PathId, TargetId, Lun );
#endif
}
__forceinline void CompleteSrb( PVOID pDevExt, PSCSI_REQUEST_BLOCK pSrb)
{
#ifdef USE_STORPORT
	StorPortNotification(RequestComplete, pDevExt, pSrb ); 
#else
	ScsiPortNotification(RequestComplete,pDevExt,pSrb);
	ScsiPortNotification(NextRequest,pDevExt,NULL);
#endif
}


#define REVERSE_LONG(Long) {            \
    UCHAR tmp;                          \
    PFOUR_BYTE l = (PFOUR_BYTE)(Long);  \
    tmp = l->Byte3;                     \
    l->Byte3 = l->Byte0;                \
    l->Byte0 = tmp;                     \
    tmp = l->Byte2;                     \
    l->Byte2 = l->Byte1;                \
    l->Byte1 = tmp;                     \
    }
/////
extern PDRIVER_OBJECT orgDriverObject; 

