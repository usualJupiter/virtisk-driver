///By Fanxiushu 2013-08-10

#pragma once

#include "user_intf.h"

#define  DISK_NAME_LEN             8   //磁盘设备名字

//SCSI适配器,
struct adapter_t
{
	PDRIVER_OBJECT        driver_object; //
	LIST_ENTRY            vdisk_head;   // vdisk_t
	KSPIN_LOCK            lock;         //
	BOOLEAN               is_disk_creating;   //正在创建磁盘
	BOOLEAN               is_disk_deleting;   //正在删除磁盘

	PDEVICE_OBJECT        ioctl_device;  /// user device.
};

///磁盘设备
struct vdisk_t
{
	LIST_ENTRY            list;                        // 挂载到 adapter_t

	volatile LONG         ref_count;  //
	void                  (*obj_free)(PVOID obj); 
	
	///////
	BOOLEAN               is_valid;                    // 此磁盘是否有效

	BOOLEAN               is_cdrom;                    // 是否光盘设备
    BOOLEAN               is_readonly;                 // 是否只读设备
	adapter_t*            adapter;                     // 适配器
	CHAR                  disk_name[ DISK_NAME_LEN +2 ];  // 创建设备时候，用来唯一标志这个设备

	/// 磁盘所处位置
	ULONG                 path_id;
	ULONG                 target_id;
	ULONG                 lun_id; 

	////
	ULONG                 block_size;                   // 扇区大小
	ULARGE_INTEGER        disk_size;                    // 磁盘大小

	///
	volatile LONG         CountofOutStandSrbIO;        //  此计数目的是为了统计正在上层驱动回调函数里的SRB个数，为了在动态删除磁盘时候，确保正在回调函数的SRB全部处理完。

	KSPIN_LOCK            vd_lck;                      //  此虚拟磁盘结构的锁

	LIST_ENTRY            srbs_head;                   //  vsrb_t; 挂载等待处理的 SRB, 主要是 读和写的 SRB 

	///
	user_intf_t           user_intf;                   // 用户接口，完成实际的数据读写
};

//逻辑单元,目前只用于判断磁盘位置是否被占用
struct vlun_t
{
	UCHAR                 path_id;
	UCHAR                 target_id;
	UCHAR                 lun;
	///////
};

////
struct vsrb_t
{
	LIST_ENTRY            list;
	///
	PSCSI_REQUEST_BLOCK   srb;
};

///创建虚拟磁盘结构传递进去的参数
enum intf_type_e
{
	INTF_TYPE_MEMORY = 0, //内存磁盘
	INTF_TYPE_IOCTL  = 1, //所有请求发送到应用层处理
};
struct create_param_t
{
	adapter_t*        adapter; 
	const char*       disk_name;
	ULARGE_INTEGER    disk_size;
	BOOLEAN           is_cdrom;
	BOOLEAN           is_readonly;
	intf_type_e       intf_type;    //用户接口类型
	PVOID             intf_param;   //用户接口参数,根据类型决定
};
/////function

//init user disk
NTSTATUS user_disk_init( PDRIVER_OBJECT driver_object, adapter_t* adapter);
void user_disk_deinit( adapter_t* adapter);

//IOCTL
#ifdef USE_USERIOCTL
NTSTATUS ioctl_init( adapter_t* a );
void ioctl_deinit( adapter_t* a );
NTSTATUS ioctl_func_createclose( PDEVICE_OBJECT dev, PIRP irp );
NTSTATUS ioctl_func_devicecontrol( PDEVICE_OBJECT dev, PIRP irp );
#endif

////
NTSTATUS create_vdisk_device( 
             struct create_param_t* param, 
			 struct vdisk_t** ppdisk );
NTSTATUS destroy_vdisk_device( adapter_t* a, const char* disk_name );

struct vdisk_t* find_vdisk_device( adapter_t* a, 
	              ULONG pathId, ULONG targetId, ULONG lunId);

