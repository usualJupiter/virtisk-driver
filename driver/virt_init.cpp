//By Fanxiushu 2013-08-03

#include "vdisk.h"

ULONG VirtHwFindAdapter(IN PVOID PDevExt,
					   IN PVOID PHwContext,        // Miniport's PDO
					   IN PVOID PBusInformation,   // Miniport's FDO.
#ifdef USE_STORPORT
					   IN PVOID LowerDo, 
#endif
					   IN PCHAR PArgumentString,
					   IN OUT PPORT_CONFIGURATION_INFORMATION pConfigInfo,
					   IN PBOOLEAN pAgain)
{
	*pAgain = FALSE;

	DPT("VirtHwFindAdapter STRUC_LEN=%d\n", pConfigInfo->Length );

#ifndef USE_STORPORT // SCSIPORT模式下，只运行运行一次
	
	////
	static BOOLEAN only_once = FALSE; 
	if( only_once ){
		DPT("Has exists Adapter.\n");
		return SP_RETURN_NOT_FOUND;
	}
	only_once = TRUE;

#endif

	////config info
	pConfigInfo->AlignmentMask = 0x03;
	pConfigInfo->AutoRequestSense = TRUE;

	pConfigInfo->NumberOfPhysicalBreaks = 8; //

	pConfigInfo->Master = TRUE;
	pConfigInfo->CachesData = FALSE;
	pConfigInfo->NumberOfBuses = 1;
	pConfigInfo->MaximumNumberOfTargets = SCSI_MAXIMUM_TARGETS;
	pConfigInfo->MaximumNumberOfLogicalUnits = SCSI_MAXIMUM_LOGICAL_UNITS;
	pConfigInfo->Dma32BitAddresses = FALSE;
	pConfigInfo->Dma64BitAddresses = SCSI_DMA64_MINIPORT_SUPPORTED;
	pConfigInfo->MaximumTransferLength =  SP_UNINITIALIZED_VALUE; //ulimit
	pConfigInfo->MultipleRequestPerLu = TRUE;
	pConfigInfo->ScatterGather = TRUE;
/*	pConfigInfo->TaggedQueuing = FALSE; *////no modify this value ,否则storport安装不上，奇怪!!!
	pConfigInfo->WmiDataProvider  = FALSE; // NO WMI

#ifdef USE_STORPORT
	pConfigInfo->VirtualDevice = TRUE; //虚拟设备
	pConfigInfo->SynchronizationModel = StorSynchronizeFullDuplex;
    pConfigInfo->MapBuffers = STOR_MAP_ALL_BUFFERS;
#endif
	
	/////初始化用户磁盘结构
	
	if( !NT_SUCCESS( user_disk_init( orgDriverObject, (adapter_t*)PDevExt) ) ){
		DPT("-----### UserDisk Initialize Error.\n");
		
		return SP_RETURN_NOT_FOUND; 
	}
	/////test create  a test disk
	create_param_t ct; ct.adapter = (adapter_t*)PDevExt; ct.disk_name = "FXS.T1";
	ct.is_cdrom = FALSE; ct.is_readonly = FALSE; ct.disk_size.QuadPart = 1024*1024*30; ct.intf_type = INTF_TYPE_MEMORY;
	vdisk_t* disk = 0; create_vdisk_device( &ct, &disk );   if( disk) obj_deref( disk ); 
	ct.disk_name = "FXS.T2"; create_vdisk_device( &ct, &disk );   if( disk) obj_deref( disk );

	return SP_RETURN_FOUND; 
}

BOOLEAN VirtHwInitialize(PVOID pDevExt)
{
	DPT("VirtHwInitialize; DIRQL=%d\n",KeGetCurrentIrql());

	return TRUE;
}

BOOLEAN VirtHwResetBus(PVOID pDevExt,ULONG PathId)
{
	DPT("VirtHwResetBus\n");

	return TRUE;
}

SCSI_ADAPTER_CONTROL_STATUS 
VirtHwAdapterControl(IN PVOID PDevExt,
                  IN SCSI_ADAPTER_CONTROL_TYPE ControlType,IN PVOID Parameters)												
{
	DPT("VirtHwAdapterControl\n");

	SCSI_ADAPTER_CONTROL_STATUS status = ScsiAdapterControlSuccess;

	switch(ControlType)
	{
	case ScsiQuerySupportedControlTypes:
		{
			PSCSI_SUPPORTED_CONTROL_TYPE_LIST pList = (PSCSI_SUPPORTED_CONTROL_TYPE_LIST)Parameters;
			pList->SupportedTypeList[ScsiStopAdapter] = TRUE;
			pList->SupportedTypeList[ScsiRestartAdapter] = TRUE;
			pList->SupportedTypeList[ScsiQuerySupportedControlTypes] = TRUE;
			DPT("*******MiniportAdapterControl...ScsiQuerySupportedControlTypes(stop,restart,query)\n");
		}
		break;

	case ScsiStopAdapter:
		DPT("*******MiniportAdapterControl...ScsiStopAdapter,do nothing\n");
		break;

	case ScsiRestartAdapter:
		DPT("*******MiniportAdapterControl...ScsiRestartAdapter.\n");
	//	ScsiPortNotification(RequestTimerCall,pDeviceExt,MiniportCheckFinishTimer,MINIPORT_TIMER_PERIOD);
		break;

	default:
		status = ScsiAdapterControlUnsuccessful;
		break;
	}

	return status;
}

///StorPort
#ifdef USE_STORPORT

VOID VirtHwFreeAdapterResources(IN PVOID pDevExt)
{
	DPT("VirtHwFreeAdapterResources.\n"); 
	////
	user_disk_deinit( (adapter_t*)pDevExt ); //析构用户磁盘结构
}

VOID VirtHwProcessServiceRequest(IN PVOID pDevExt, IN PVOID Irp)
{
	DPT("VirtHwProcessServiceRequest.\n");
	NTSTATUS status = STATUS_INVALID_DEVICE_REQUEST;
	PIRP pIrp = (PIRP)Irp;
	////
	pIrp->IoStatus.Status = status; 
	IoCompleteRequest( pIrp, IO_NO_INCREMENT ); 
}
#endif


BOOLEAN VirtHwStartIo( PVOID pDevExt , PSCSI_REQUEST_BLOCK  pSrb)
{
//	DPT("VirtHwStartIo Function=0x%x\n",pSrb->Function );

	UCHAR    SrbStatus = SRB_STATUS_INVALID_REQUEST;

	pSrb->ScsiStatus = SCSISTAT_GOOD; //
	
	switch(pSrb->Function)
	{
	case SRB_FUNCTION_EXECUTE_SCSI:
		return VirtExecuteScsiMain( pDevExt, pSrb ); 
		break;
	case SRB_FUNCTION_IO_CONTROL:
		return VirtIoControl( pDevExt, pSrb );
		break;

	case SRB_FUNCTION_POWER:
		SrbStatus = SRB_STATUS_SUCCESS; //do nothing, GOOD
		break;
	case SRB_FUNCTION_SHUTDOWN:
		SrbStatus = SRB_STATUS_SUCCESS; // do nothing, GOOD
		break;

#ifdef USE_STORPORT
	case SRB_FUNCTION_RESET_LOGICAL_UNIT: // for storport driver
		DPT("SRB_FUNCTION_RESET_LOGICAL_UNIT\n");
		StorPortCompleteRequest(
			pDevExt,
			pSrb->PathId,
			pSrb->TargetId,
			pSrb->Lun,
			SRB_STATUS_BUSY
			);
		SrbStatus = SRB_STATUS_SUCCESS;
		break;
	case SRB_FUNCTION_RESET_DEVICE:  // for storport driver
		DPT("SRB_FUNCTION_RESET_DEVICE\n");
		StorPortCompleteRequest(
			pDevExt,
			pSrb->PathId,
			pSrb->TargetId,
			SP_UNTAGGED,
			SRB_STATUS_TIMEOUT
			);
		SrbStatus = SRB_STATUS_SUCCESS;
		break;
#endif // STORPORT

	case SRB_FUNCTION_PNP:
		DPT("SRB_FUNCTION_PNP PnpAction=%d.\n", ((PSCSI_PNP_REQUEST_BLOCK)pSrb)->PnPAction );
		SrbStatus = SRB_STATUS_BAD_FUNCTION; 
		break;

	default:
		SrbStatus = SRB_STATUS_INVALID_REQUEST; 
		DPT("*******SRB_FUNCTION_unknow %d\n",pSrb->Function);
		break;
	}

	pSrb->SrbStatus = SrbStatus; 
	
	CompleteSrb( pDevExt, pSrb ); 
	///
	return TRUE;
}



