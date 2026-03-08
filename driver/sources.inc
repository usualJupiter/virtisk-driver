
#By Fanxiushu 2013-08-03

TARGETNAME=../../virtdisk

TARGETTYPE=MINIPORT

DRIVERTYPE=WDM

TARGETLIBS=$(TARGETLIBS) \
                         $(DDK_LIB_PATH)\hal.lib \
                         $(DDK_LIB_PATH)\ntoskrnl.lib


# !IF $(ALPHA) || $(AXP64) || $(IA64)
# TARGETLIBS=$(TARGETLIBS) $(SDK_LIB_PATH)\libcntpr.lib
# !ENDIF

MSC_WARNING_LEVEL=/W3 /WX

SOURCES= main.cpp \
         virt_init.cpp \
		 virt_scsi.cpp \
		 ioctl.cpp \
		 user_disk.cpp \
		 user_intf.cpp 
