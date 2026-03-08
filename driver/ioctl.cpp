/// By Fanxiushu 2013-08-10

#include "vdisk.h"

#define  DEV_NAME   L"\\Device\\VirtDisk"
#define  DOS_NAME   L"\\DosDevices\\VirtDisk"

NTSTATUS ioctl_init( adapter_t* a )
{
	NTSTATUS status = STATUS_SUCCESS;
	UNICODE_STRING name; RtlInitUnicodeString( &name, DEV_NAME);
	status = IoCreateDevice( a->driver_object, 0, &name, FILE_DEVICE_VIRTDISK, 0, FALSE, &a->ioctl_device ); 
	if( !NT_SUCCESS(status)){
		DPT("Create Control Device Error<%u>\n",status);
		return status;
	}
	UNICODE_STRING lname; RtlInitUnicodeString( &lname, DOS_NAME ); 
	status = IoCreateSymbolicLink( &lname, &name );
	if( !NT_SUCCESS(status) ){
		IoDeleteDevice( a->ioctl_device ); a->ioctl_device = NULL; 
		return status ; 
	}

	a->ioctl_device->Flags &= ~DO_DEVICE_INITIALIZING; //一切就绪，准备接收IRP
	///
	return status;
}

void ioctl_deinit( adapter_t* a )
{
	UNICODE_STRING lname; RtlInitUnicodeString( &lname, DOS_NAME ); 
	IoDeleteSymbolicLink( &lname );
	IoDeleteDevice( a->ioctl_device ); a->ioctl_device = NULL; 
}

NTSTATUS ioctl_func_createclose( PDEVICE_OBJECT dev, PIRP irp )
{
	NTSTATUS status = STATUS_SUCCESS; 
	PIO_STACK_LOCATION irpStack = IoGetCurrentIrpStackLocation( irp );

	////
	irp->IoStatus.Status = status;
	irp->IoStatus.Information = 0;
	IoCompleteRequest( irp, IO_NO_INCREMENT);
	return status; 
}

NTSTATUS ioctl_func_devicecontrol( PDEVICE_OBJECT dev, PIRP irp )
{
	NTSTATUS status = STATUS_SUCCESS; 
	PIO_STACK_LOCATION irpStack = IoGetCurrentIrpStackLocation( irp );

	////
	irp->IoStatus.Status = status;
	irp->IoStatus.Information = 0;
	IoCompleteRequest( irp, IO_NO_INCREMENT);
	return status; 
}

