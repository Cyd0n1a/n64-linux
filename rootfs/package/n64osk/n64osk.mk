# SPDX-License-Identifier: GPL-3.0-or-later
# Copyright (C) 2026 Amanda Hariette Scott
################################################################################
#
# n64osk - on-screen keyboard (source in userland/n64osk)
#
################################################################################

N64OSK_VERSION = local
N64OSK_SITE = $(BR2_EXTERNAL_N64LINUX_PATH)/../userland/n64osk
N64OSK_SITE_METHOD = local
N64OSK_LICENSE = GPL-3.0+
N64OSK_LICENSE_FILES = osk.c

define N64OSK_BUILD_CMDS
	$(TARGET_MAKE_ENV) $(MAKE) -C $(@D) CC="$(TARGET_CC)" \
		CFLAGS="$(TARGET_CFLAGS)" LDFLAGS="$(TARGET_LDFLAGS)" WERROR= n64osk
endef

define N64OSK_INSTALL_TARGET_CMDS
	$(INSTALL) -D -m 0755 $(@D)/n64osk $(TARGET_DIR)/usr/sbin/n64osk
endef

$(eval $(generic-package))
