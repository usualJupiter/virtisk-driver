/// By Fanxiushu 2013-08-10

#include "vdisk.h"

NTSTATUS user_disk_init( PDRIVER_OBJECT driver_object, adapter_t* adapter)
{
	NTSTATUS status = STATUS_SUCCESS; 
	RtlZeroMemory( adapter, sizeof(adapter_t) ); 

	adapter->driver_object = driver_object; 

	InitializeListHead( &adapter->vdisk_head ); //
	KeInitializeSpinLock( &adapter->lock ); //
	adapter->is_disk_creating = FALSE;
	adapter->is_disk_deleting = FALSE; 

	////
#ifdef USE_USERIOCTL
	status = ioctl_init( adapter ); 
	if( !NT_SUCCESS(status)){
		DPT("Create Control Device Error.<%u>\n",status );
		return status;
	}
#endif
	////
	//////
	return status ;
}

void user_disk_deinit( adapter_t* adapter)
{
	adapter->is_disk_deleting = TRUE; //删除磁盘，为了确保不再调用磁盘创建函数.
	////
	///删除所有磁盘
	KIRQL kirql;
	while(TRUE){
		CHAR disk_name[ DISK_NAME_LEN + 2 ]; 
		BOOLEAN found = FALSE; 
		KeAcquireSpinLock( &adapter->lock, &kirql);
		if( !IsListEmpty( &adapter->vdisk_head) ){
			vdisk_t* disk = CONTAINING_RECORD( adapter->vdisk_head.Flink, vdisk_t, list ); 
			memcpy( disk_name, disk->disk_name, DISK_NAME_LEN + 2 ); //
			found = TRUE;
		}
		KeReleaseSpinLock( &adapter->lock, kirql );
		////
		if( !found ) break;

		destroy_vdisk_device( adapter, disk_name ); //删除磁盘
	}

	///
#ifdef USE_USERIOCTL
	ioctl_deinit( adapter ); 
#endif
	////
}

////
static void __vdisk_free( PVOID obj )
{
	vdisk_t* disk = (vdisk_t*)obj;
	
	disk->user_intf.close( disk ); //最后的清除

	DPT("-- Free vdisk Object [%s].", disk->disk_name );
	///
	ExFreePool( disk );
}

static vdisk_t* __find_vdisk_from_name( adapter_t* a, const char* name )
{
	vdisk_t* disk = NULL; 
	for( PLIST_ENTRY entry = a->vdisk_head.Flink; entry != &a->vdisk_head; entry=entry->Flink ){
		disk = CONTAINING_RECORD( entry, vdisk_t, list ); 
		if( _stricmp( disk->disk_name, name ) == 0 ) { //找到磁盘设备
			return disk; 
		}
	}
	return NULL;
}
static BOOLEAN __get_vdisk_logical_unit( adapter_t* a, vdisk_t* disk )
{
	ULONG path_id = 0, target_id =0, lun_id = 0; 

	for( target_id=0; target_id <SCSI_MAXIMUM_TARGETS; ++target_id ){
		////
		for( lun_id = 0; lun_id <SCSI_MAXIMUM_LOGICAL_UNITS; ++lun_id){
			///如果这个位置没有被占用，说明可以创建
			vlun_t* lun = (vlun_t*)GetLogicalUnit( a, (UCHAR)path_id, (UCHAR)target_id, (UCHAR)lun_id); 
			if( lun ){
				continue; //
			}
			///
			///
			KIRQL kirql;
			BOOLEAN idle_slot = TRUE;
			KeAcquireSpinLock( &a->lock, &kirql );
			for( PLIST_ENTRY entry = a->vdisk_head.Flink; entry != &a->vdisk_head; entry=entry->Flink){
				vdisk_t* dd = CONTAINING_RECORD( entry, vdisk_t, list );
				if( dd->path_id == path_id && dd->target_id==target_id && dd->lun_id == lun_id){
					idle_slot = FALSE;
					break;
				}

			}
			KeReleaseSpinLock( &a->lock, kirql );

			if( idle_slot ){
				disk->path_id = path_id;
				disk->target_id = target_id;
				disk->lun_id = lun_id;
				///
				return TRUE;
			}
			/////

		}// end for
	}//end for
	///
	return FALSE;
}
NTSTATUS create_vdisk_device( 
             struct create_param_t* param, 
			 struct vdisk_t** ppdisk )
{
	NTSTATUS status = STATUS_SUCCESS;
	KIRQL kirql;
	PLIST_ENTRY entry;
	adapter_t*  a = param->adapter; 
	struct vdisk_t* disk = NULL;

	*ppdisk = NULL; 

	KeAcquireSpinLock( &a->lock, &kirql );
	if( a->is_disk_creating || a->is_disk_deleting || __find_vdisk_from_name( a, param->disk_name ) ){
		status = STATUS_OBJECT_NAME_EXISTS; 
		if( a->is_disk_creating || a->is_disk_deleting ) status = STATUS_DEVICE_BUSY;
		
		KeReleaseSpinLock( &a->lock, kirql );

		DPT("---Disk Device Name Exists.\n");
		return status; 
	}
	else{
		a->is_disk_creating = TRUE; //正常创建，阻止其他创建操作，直到本次创建完成
		////
	}
	KeReleaseSpinLock( &a->lock, kirql ); 

	///////////////
	disk = (struct vdisk_t*)ExAllocatePoolWithTag( NonPagedPool, sizeof(struct vdisk_t) ,'FXSD' ); 
	if( !disk ){
		status = STATUS_INSUFFICIENT_RESOURCES; 
		DPT("ExAllocatePoolWithTag Error.\n");
		goto E; 
	}
	RtlZeroMemory( disk, sizeof(vdisk_t) ); 

	disk->adapter = a;
	strncpy( disk->disk_name, param->disk_name, DISK_NAME_LEN ); 
	disk->ref_count =  1 ; //引用计数
	disk->obj_free = __vdisk_free ; // 
	disk->is_valid = TRUE; 
	disk->is_cdrom = param->is_cdrom;
	disk->is_readonly = param->is_readonly;
	disk->block_size =  SECTOR_SIZE; //
	disk->disk_size = param->disk_size; 
	KeInitializeSpinLock( &disk->vd_lck );  ///
	InitializeListHead( &disk->srbs_head ); /// 
	disk->CountofOutStandSrbIO = 0;   ///

	///查找一个空闲的位置为创建磁盘设备	
	if( !__get_vdisk_logical_unit( a, disk ) ){ //
		status = STATUS_INSUFFICIENT_RESOURCES; //
		DPT("Not Found Empty Unit.\n");
		goto E;
	}

	////初始化用户接口
	if( !NT_SUCCESS( (status = user_intf_init( disk, param)) ) ){
		DPT("user_intf_init error <%x>\n", status );
		goto E;
	}

	status = STATUS_SUCCESS; 
	/////
	obj_ref( disk ); //增加计数
	
	ExInterlockedInsertTailList( &a->vdisk_head, &disk->list, &a->lock ); //挂载到 adapter_t 里
	
	/////告诉系统总线，有磁盘设备添加
	NotifyBusChanged( a ); ///
	//////

E:
	if( !NT_SUCCESS(status) ){
		if( disk ){ 
			ExFreePool( disk );
			disk = NULL;
		}
	}
	
	*ppdisk = disk ; 
	a->is_disk_creating = FALSE; //设置为不忙
	///
	return status; 
}

NTSTATUS destroy_vdisk_device( adapter_t* a, const char* disk_name )
{
	NTSTATUS status = STATUS_SUCCESS;
	KIRQL kirql;
	vdisk_t*  disk = NULL; 

	a->is_disk_deleting = TRUE; //正在删除

	KeAcquireSpinLock( &a->lock, &kirql );
	disk = __find_vdisk_from_name( a, disk_name );
	if(disk ){
		disk->is_valid = FALSE; //设置为无效，表示已经移除此磁盘
		RemoveEntryList( &disk->list ); //从链表移除结构
	}
	KeReleaseSpinLock( &a->lock, kirql ); 
	if( !disk ){
		a->is_disk_deleting = FALSE; //
		DPT("destroy_vdisk_device: disk not exists\n");
		return STATUS_NO_SUCH_DEVICE; 
	}

	//下面的判断用来确保正在回调函数里处理的SRB，已经全部被处理;
	//虽然经过上面代码，从队列移除了此磁盘结构，但无法保证先前找到的SRB还在回调函数里处理.
	while( disk->CountofOutStandSrbIO > 0 ){
		if( KeGetCurrentIrql() < DISPATCH_LEVEL ){ //如果较低LEVEL，睡眠一会，高的LEVEL，直接死循环
			LARGE_INTEGER tmo;tmo.QuadPart = -10000; 
			KeDelayExecutionThread( KernelMode, FALSE, &tmo); 
		}
	}
	///
	disk->user_intf.cleanup( disk ); //清除用户接口,删除排队的SRB以及其他

	////
	a->is_disk_deleting = FALSE; //
	obj_deref( disk );//减少计数，不用的话，删除disk的内存

	/////
	NotifyBusChanged( a ); //告诉系统总线，有磁盘删除
	///
	return status; 
}

//根据 磁盘所处的位置查找磁盘
struct vdisk_t* find_vdisk_device( adapter_t* a, 
	              ULONG pathId, ULONG targetId, ULONG lunId)
{
	struct vdisk_t* vd = NULL;
	KIRQL kirql;

	KeAcquireSpinLock( &a->lock, &kirql ); 
	
	for( PLIST_ENTRY  entry = a->vdisk_head.Flink; entry != &a->vdisk_head; entry = entry->Flink ){
		vdisk_t* disk = CONTAINING_RECORD( entry, vdisk_t, list );
		if( (disk->path_id == pathId) && 
			(disk->target_id == targetId) && 
			(disk->lun_id == lunId) && 
			 disk->is_valid )
		{
			vd = disk;
			obj_ref( disk ); //增加引用计数
			InterlockedIncrement( &disk->CountofOutStandSrbIO ); //增加正在回调函数处理中的SRB 个数
			break;
		}
	}

	KeReleaseSpinLock( &a->lock, kirql );
	///
	return vd; 
}

