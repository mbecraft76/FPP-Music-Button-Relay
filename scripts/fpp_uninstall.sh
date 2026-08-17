#!/bin/bash

# fpp-plugin-RelayButton uninstall script
# Safe to run more than once: rm -f is a no-op if the file is already gone.

rm -f /etc/cron.d/fpp-plugin-RelayButton

# No restartFlag: the Plugin Manager unloads the plugin through fppd before it
# removes these files, so the uninstall has already taken effect by the time
# this runs.
