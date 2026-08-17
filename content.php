<?php
// Pin names are hardware-specific and only known to the running fppd process
// (PinCapabilities::getPinNames()), so pull them from the plugin's own API
// rather than hardcoding a list here.
$pinValues = Array("-none-" => "");
$pinsJson = @file_get_contents("http://127.0.0.1/api/plugin-apis/RelayButtonPins");
if ($pinsJson !== false) {
    $pins = json_decode($pinsJson, true);
    if (is_array($pins)) {
        foreach ($pins as $p) {
            $pinValues[$p] = $p;
        }
    }
}
?>
<div id="global" class="settings">
<h2>Relay Button Settings</h2>
<div class="container-fluid settingsTable settingsGroupTable">

  <h4>Relay 1</h4>
  <div class="row"><div class="col-auto">Relay 1 output pin:</div>
    <div class="col-auto"><?php PrintSettingSelect("Relay 1 Pin", "Relay1Pin", 0, 0, "", $pinValues, "fpp-plugin-RelayButton"); ?></div>
  </div>
  <div class="row"><div class="col-auto">Relay 1 hold duration (seconds):</div>
    <div class="col-auto"><?php PrintSettingTextSaved("Relay1HoldSeconds", 0, 0, 8, 8, "fpp-plugin-RelayButton", "5"); ?></div>
  </div>

  <h4>Relay 2</h4>
  <div class="row"><div class="col-auto">Relay 2 output pin:</div>
    <div class="col-auto"><?php PrintSettingSelect("Relay 2 Pin", "Relay2Pin", 0, 0, "", $pinValues, "fpp-plugin-RelayButton"); ?></div>
  </div>
  <div class="row"><div class="col-auto">Relay 2 hold duration (seconds):</div>
    <div class="col-auto"><?php PrintSettingTextSaved("Relay2HoldSeconds", 0, 0, 8, 8, "fpp-plugin-RelayButton", "5"); ?></div>
  </div>

  <h4>Email</h4>
  <div class="row"><div class="col-auto">Daily summary send time (24h HH:MM):</div>
    <div class="col-auto"><?php PrintSettingTextSaved("SummaryTime", 0, 0, 8, 8, "fpp-plugin-RelayButton", "23:55"); ?></div>
  </div>
  <div class="row"><div class="col-auto">Summary email recipient (blank = use FPP's Settings &rarr; Email recipient):</div>
    <div class="col-auto"><?php PrintSettingTextSaved("SummaryEmail", 0, 0, 64, 32, "fpp-plugin-RelayButton", ""); ?></div>
  </div>

  <div class="row"><div class="col-md">
    The button side of this is wired up on FPP's own
    <a href="gpio.php">GPIO Input Setup</a> page - set the button pin's action to
    <b>Relay Button Trigger</b>. One button press closes both relays at once,
    each opening automatically after its own hold duration above.
  </div></div>

  <h4>Statistics</h4>
  <div class="row"><div class="col-auto">
    <button type="button" class="btn btn-danger" onclick="rbResetTotalPresses()">Reset Total Button Presses</button>
  </div></div>

</div>
</div>

<script type='text/javascript'>
function rbResetTotalPresses() {
    if (!confirm("Reset the all-time Total Button Presses count back to 0? This cannot be undone.")) {
        return;
    }
    $.post("/api/plugin-apis/RelayButtonResetTotal", function () {
        alert("Total Button Presses has been reset to 0.");
    });
}
</script>
