///By fanxiushu 2013-08-03

#include "vdisk.h"

//init disk miniport

#ifdef USE_STORPORT // STORPORT

NTSTATUS init_disk_miniport( PDRIVER_OBJECT DriverObject, PUNICODE_STRING reg_str)
{
	NTSTATUS status = STATUS_UNSUCCESSFUL;
	VIRTUAL_HW_INITIALIZATION_DATA HwInitData;

	RtlZeroMemory( &HwInitData, sizeof(VIRTUAL_HW_INITIALIZATION_DATA) ); 
	HwInitData.HwInitializationDataSize = sizeof(VIRTUAL_HW_INITIALIZATION_DATA); 

	HwInitData.HwFindAdapter    = VirtHwFindAdapter; //查找设备
	HwInitData.HwInitialize     = VirtHwInitialize;  //设备初始化
	HwInitData.HwStartIo        = VirtHwStartIo; //处理SRB
	HwInitData.HwResetBus       = VirtHwResetBus;
	HwInitData.HwAdapterControl = VirtHwAdapterControl; 
	HwInitData.HwFreeAdapterResources = VirtHwFreeAdapterResources;
	HwInitData.HwProcessServiceRequest = VirtHwProcessServiceRequest;
	///
	HwInitData.AdapterInterfaceType = Internal; //内部
	
//	HwInitData.TaggedQueuing = TRUE;
//	HwInitData.ReceiveEvent = TRUE;
	HwInitData.MultipleRequestPerLu = TRUE; // 
	HwInitData.AutoRequestSense = TRUE;

	//extension
	HwInitData.DeviceExtensionSize = sizeof(adapter_t ); 
	HwInitData.SpecificLuExtensionSize = sizeof( vlun_t);
	HwInitData.SrbExtensionSize = sizeof(vsrb_t ); 

	////
	status = StorPortInitialize( DriverObject, reg_str, (PHW_INITIALIZATION_DATA)&HwInitData , NULL ); 
	////
	DPT("-+DriverEntry: StorPortInitialize ret=0x%x\n", status );
	return status;
}

#else //SCSIPORT
NTSTATUS init_disk_miniport( PDRIVER_OBJECT DriverObject, PUNICODE_STRING reg_str)
{
	NTSTATUS status = STATUS_UNSUCCESSFUL;

	HW_INITIALIZATION_DATA HwInitData;

	RtlZeroMemory( &HwInitData, sizeof(HW_INITIALIZATION_DATA) ); 
	HwInitData.HwInitializationDataSize = sizeof(HW_INITIALIZATION_DATA); 

	HwInitData.HwFindAdapter    = VirtHwFindAdapter; //查找设备
	HwInitData.HwInitialize     = VirtHwInitialize;  //设备初始化
	HwInitData.HwStartIo        = VirtHwStartIo; //处理SRB
	HwInitData.HwResetBus       = VirtHwResetBus;
	HwInitData.HwAdapterControl = VirtHwAdapterControl; 

	///参数初始化

	HwInitData.AdapterInterfaceType = Isa;//Internal; //内部
	

	HwInitData.MapBuffers = 1 ; // 
	HwInitData.MultipleRequestPerLu = TRUE; // 
	HwInitData.AutoRequestSense = TRUE;


	//extension
	HwInitData.DeviceExtensionSize = sizeof(adapter_t ); 
	HwInitData.SpecificLuExtensionSize = sizeof( vlun_t);
	HwInitData.SrbExtensionSize = sizeof(vsrb_t ); 

	///
	status = ScsiPortInitialize( DriverObject, reg_str, &HwInitData , NULL ); 
	////
	DPT("+DriverEntry: ScsiPortInitialize ret=0x%x\n", status );
	return status;

}
#endif // USE_STORPORT


///////
#ifdef USE_USERIOCTL

/// replace dispatch function;
static PDRIVER_DISPATCH    org_dispatch_tbl[IRP_MJ_MAXIMUM_FUNCTION+1] ;

static NTSTATUS NewDispatch( PDEVICE_OBJECT dev, PIRP irp )
{
	NTSTATUS status = STATUS_SUCCESS; 
	PIO_STACK_LOCATION irpStack = IoGetCurrentIrpStackLocation( irp ); 

	if( dev->DeviceType != FILE_DEVICE_VIRTDISK ){ //不是自定义的设备
		return org_dispatch_tbl[ irpStack->MajorFunction ] ( dev, irp ); 
	}
	////
	switch( irpStack->MajorFunction)
	{
	case IRP_MJ_CREATE:
	case IRP_MJ_CLOSE:
	case IRP_MJ_CLEANUP:
		return ioctl_func_createclose( dev,irp);
		break;
	case IRP_MJ_DEVICE_CONTROL:
		return ioctl_func_devicecontrol( dev, irp ); 
		break;
	}
	//////
	irp->IoStatus.Status = status;
	irp->IoStatus.Information = 0;
	IoCompleteRequest( irp, IO_NO_INCREMENT);
	return status; 
}

//Unload
static PDRIVER_UNLOAD org_unload = NULL;
static void Driver_Unload(PDRIVER_OBJECT DriverObject )
{
	if( org_unload){
		org_unload( DriverObject );
	}
	////
	DPT("DriverUnload.\n");
}

#endif // USE_USERIOCTL

/////
PDRIVER_OBJECT  orgDriverObject = 0; // 全局

extern "C" NTSTATUS 
DriverEntry( PDRIVER_OBJECT DriverObject, PUNICODE_STRING reg_str)
{
	NTSTATUS status = STATUS_UNSUCCESSFUL;

	orgDriverObject = DriverObject;

	status = init_disk_miniport( DriverObject, reg_str );
	
	////
#ifdef USE_USERIOCTL //
	if(NT_SUCCESS(status)){
		org_unload = DriverObject->DriverUnload; 
		DriverObject->DriverUnload = Driver_Unload; 
		///
		memcpy( org_dispatch_tbl , DriverObject->MajorFunction, sizeof( DriverObject->MajorFunction ) ); 

		DriverObject->MajorFunction[IRP_MJ_CREATE] = 
		DriverObject->MajorFunction[IRP_MJ_CLEANUP] = 
		DriverObject->MajorFunction[IRP_MJ_CLOSE] = 
		DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] = NewDispatch; 
	}
#endif
	/////
	return status; 
}


