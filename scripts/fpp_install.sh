#!/bin/bash
set -e

# fpp-plugin-RelayButton install script

BASEDIR=$(dirname $0)
cd $BASEDIR
cd ..
make "SRCDIR=${SRCDIR}"

# This lifecycle script runs as root, so writing directly under /etc/cron.d
# needs no sudo (see fpp_uninstall.sh, which removes it the same way).
cat > /etc/cron.d/fpp-plugin-RelayButton << 'EOF'
# fpp-plugin-RelayButton: checks every 5 min whether it's time to send the
# configured daily summary email; the script itself decides whether to act.
*/5 * * * * fpp /usr/bin/php /home/fpp/media/plugins/fpp-plugin-RelayButton/scripts/daily_summary.php >/dev/null 2>&1
EOF

# No restartFlag: the plugin declares FPP_PLUGIN_SUPPORTS_UNLOAD and the Plugin
# Manager asks fppd to load it as soon as this script finishes, so asking the
# user to restart would interrupt a running show for nothing.
