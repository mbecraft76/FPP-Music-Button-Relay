<?php
// Run every 5 minutes from /etc/cron.d/fpp-plugin-RelayButton. Decides for
// itself whether it's actually time to send, so changing the configured send
// time in the settings page doesn't require touching cron.

$pluginConfigFile = "/home/fpp/media/config/plugin.fpp-plugin-RelayButton";
$fppSettingsFile = "/home/fpp/media/settings";
// Flat files directly under plugindata, prefixed with the plugin name -
// matches the real convention other installed plugins use (fpp-after-hours-*),
// not a per-plugin subdirectory. Must match RelayButtonPlugin.cpp's dataFile.
$dataFile = "/home/fpp/media/plugindata/fpp-plugin-RelayButton-presses.json";
$markerFile = "/home/fpp/media/plugindata/fpp-plugin-RelayButton-last_summary_sent";

$pluginSettings = file_exists($pluginConfigFile) ? @parse_ini_file($pluginConfigFile) : array();
$fppSettings = file_exists($fppSettingsFile) ? @parse_ini_file($fppSettingsFile) : array();
if (!is_array($pluginSettings)) {
    $pluginSettings = array();
}
if (!is_array($fppSettings)) {
    $fppSettings = array();
}

// PHP CLI's date.timezone defaults to UTC regardless of the Pi's actual
// system/NTP timezone, so every date()/time() call below would otherwise
// run 5+ hours off from the SummaryTime the user configured. FPP's own
// settings file already has the timezone the user picked on the Time
// Config page - use that instead of the PHP-wide default.
$timezone = (isset($fppSettings['TimeZone']) && $fppSettings['TimeZone'] !== "")
    ? $fppSettings['TimeZone'] : "UTC";
date_default_timezone_set($timezone);

$summaryTime = (isset($pluginSettings['SummaryTime']) && $pluginSettings['SummaryTime'] !== "")
    ? $pluginSettings['SummaryTime'] : "23:55";
$recipient = (isset($pluginSettings['SummaryEmail']) && $pluginSettings['SummaryEmail'] !== "")
    ? $pluginSettings['SummaryEmail']
    : (isset($fppSettings['emailtoemail']) ? $fppSettings['emailtoemail'] : "");

if ($recipient === "") {
    exit(0); // nothing configured to send to
}

$today = date("Y-m-d");
$nowHM = date("H:i");

$lastSent = file_exists($markerFile) ? trim(@file_get_contents($markerFile)) : "";
if ($lastSent === $today) {
    exit(0); // already sent today
}
if ($nowHM < $summaryTime) {
    exit(0); // not time yet
}

$count = 0;
$todayPresses = array();
if (file_exists($dataFile)) {
    $data = json_decode(file_get_contents($dataFile), true);
    if (is_array($data)) {
        if (isset($data['date']) && $data['date'] === $today) {
            $count = isset($data['count']) ? intval($data['count']) : 0;
        }
        if (isset($data['recent']) && is_array($data['recent'])) {
            foreach ($data['recent'] as $p) {
                if (isset($p['epochMs']) && date("Y-m-d", intval($p['epochMs'] / 1000)) === $today) {
                    $todayPresses[] = $p;
                }
            }
        }
    }
}

if ($count <= 0) {
    exit(0); // no presses today - nothing worth emailing about
}

$hostname = trim(@shell_exec("hostname"));
$subject = "Relay Button Daily Summary - $today" . ($hostname ? " ($hostname)" : "");

$body = "Relay Button summary for $today\n\n";
$body .= "Total presses today: $count\n\n";
if (count($todayPresses) > 0) {
    $body .= sprintf("%-10s %s\n", "Time", "Song");
    $body .= str_repeat("-", 60) . "\n";
    foreach ($todayPresses as $p) {
        $t = isset($p['epochMs']) ? date("H:i:s", intval($p['epochMs'] / 1000)) : "?";
        $song = (isset($p['song']) && $p['song'] !== "") ? $p['song'] : "(none)";
        $body .= sprintf("%-10s %s\n", $t, $song);
    }
} else {
    $body .= "No presses recorded today.\n";
}

$tmpFile = tempnam("/tmp", "relaybutton-summary-");
file_put_contents($tmpFile, $body);

$cmd = "mail -s " . escapeshellarg($subject) . " " . escapeshellarg($recipient) . " < " . escapeshellarg($tmpFile);
$resultCode = 0;
system($cmd, $resultCode);
@unlink($tmpFile);

if ($resultCode === 0) {
    file_put_contents($markerFile, $today);
}
