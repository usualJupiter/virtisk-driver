///By Fanxiushu 2013-08-20

#pragma once

struct vdisk_t; 
enum intf_type_e;
struct create_param_t; 

//用户接口
struct user_intf_t
{
	///
	intf_type_e         intf_type;     // 用户接口类型

	////callback function 
	void (*execute_scsi_srb)(vdisk_t* disk, PSCSI_REQUEST_BLOCK pSrb ); //处理SRB

	void (*cleanup)( vdisk_t* disk );   // 清理
	void (*close)( vdisk_t* disk );     // 最最终的清理
	////
	PVOID  base_address;               //内存磁盘的基地址
};


/////function
NTSTATUS user_intf_init( vdisk_t* disk, create_param_t* param );

