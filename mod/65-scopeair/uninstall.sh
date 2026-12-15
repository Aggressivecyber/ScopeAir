#!/bin/sh
# Component removal only. The integrating project owns its launcher, app and
# normal-boot marker. Keep auto-start disabled until the next clean boot.
touch /tmp/scopeair.manual
rm -f /tmp/scopeair.active/run
rm -f /usr/bin/scopeair /usr/bin/scopeair-menu
rm -f /usr/share/dsomod/menu.d/65-scopeair.menu
