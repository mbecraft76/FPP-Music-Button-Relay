<script type='text/javascript'>
var rbRelays = {
    relay1: { offAtEpochMs: 0, on: false },
    relay2: { offAtEpochMs: 0, on: false }
};

function rbFormatTime(epochMs) {
    if (!epochMs) return "-";
    var d = new Date(epochMs);
    return d.toLocaleTimeString();
}

// Both relays fire together on every press, so the dashboard shows one
// countdown - whichever relay still has the most time left before it opens.
function rbRenderCountdown() {
    var el = document.getElementById("rbTimeRemaining");
    var remainingMs = 0;
    ["relay1", "relay2"].forEach(function (key) {
        var r = rbRelays[key];
        if (r.on && r.offAtEpochMs > 0) {
            remainingMs = Math.max(remainingMs, r.offAtEpochMs - Date.now());
        }
    });
    if (remainingMs <= 0) {
        el.innerHTML = "-";
    } else {
        var totalSecs = Math.ceil(remainingMs / 1000);
        var mins = Math.floor(totalSecs / 60);
        var secs = totalSecs % 60;
        el.innerHTML = mins + ":" + (secs < 10 ? "0" : "") + secs;
    }
}

function rbRenderStatus(data) {
    document.getElementById("rbTodayCount").innerHTML = data.todayCount;
    document.getElementById("rbTotalPresses").innerHTML = data.totalPresses;
    document.getElementById("rbLastSong").innerHTML = data.lastSong ? data.lastSong : "(none yet)";
    document.getElementById("rbLastPressAt").innerHTML = rbFormatTime(data.lastPressAtEpochMs);

    rbRelays.relay1 = { offAtEpochMs: data.relay1.offAtEpochMs, on: data.relay1.on };
    rbRelays.relay2 = { offAtEpochMs: data.relay2.offAtEpochMs, on: data.relay2.on };
    rbRenderCountdown();

    var rows = "";
    if (data.recentPresses && data.recentPresses.length > 0) {
        var shown = Math.min(data.recentPresses.length, 20);
        for (var i = 0; i < shown; i++) {
            var p = data.recentPresses[i];
            rows += "<tr><td>" + rbFormatTime(p.epochMs) + "</td><td class='rb-seq-col'>" + (p.song ? p.song : "(none)") + "</td></tr>";
        }
    } else {
        rows = "<tr><td colspan='2'>No presses yet today</td></tr>";
    }
    document.getElementById("rbPressLog").innerHTML = rows;
}

function rbPollStatus() {
    $.getJSON("/api/plugin-apis/RelayButtonStatus", function (data) {
        rbRenderStatus(data);
    });
}

// Live "now playing" comes from FPP's own player status, independent of our
// plugin's press log (which only knows the song at the moment of each press).
// Sequence name (not song) so static sequences with no music still show.
function rbPollCurrentSong() {
    $.getJSON("/api/fppd/status", function (data) {
        var seq = data.current_sequence ? data.current_sequence.replace(/\.fseq$/i, "") : "";
        document.getElementById("rbCurrentSong").innerHTML = seq ? seq : "(nothing playing)";
        document.getElementById("rbSongTimeRemaining").innerHTML = seq && data.time_remaining ? data.time_remaining : "-";
    });
}

function rbTestPress() {
    $.post("/api/plugin-apis/RelayButtonTestPress", function () {
        rbPollStatus();
    });
}

$(document).ready(function () {
    rbPollStatus();
    rbPollCurrentSong();
    setInterval(rbPollStatus, 2000);
    setInterval(rbPollCurrentSong, 2000);
    setInterval(rbRenderCountdown, 1000);
});
</script>
<style>
.rb-seq-col { padding-left: 30px; }
</style>

<div id="global" class="settings">
<h2>Currently Playing</h2>
<div class="container-fluid settingsTable settingsGroupTable">

  <div class="row"><div class="col-md text-center">
    <div id="rbCurrentSong" style="color:red; font-size:1.5rem; font-weight:bold;">-</div>
    <div style="font-size:1.25rem;">
      <span style="color:#66c2ff;">Song Time Remaining:</span>
      <span id="rbSongTimeRemaining" style="color:green; font-weight:bold;">-</span>
    </div>
    <div style="font-size:1.25rem; margin-top:15px;">
      <span style="color:#66c2ff;">Button Time Remaining:</span>
      <span id="rbTimeRemaining" style="color:green; font-weight:bold;">-</span>
    </div>
  </div></div>

  <hr>

  <div class="row"><div class="col-auto" style="font-size:1.25rem;">
    <span style="color:#66c2ff;">Presses Today:</span>
    <span id="rbTodayCount" style="color:green; font-weight:bold;">-</span>
  </div></div>
  <div class="row"><div class="col-auto" style="font-size:1.25rem;">
    <span style="color:#66c2ff;">Total Button Presses:</span>
    <span id="rbTotalPresses" style="color:green; font-weight:bold;">-</span>
  </div></div>
  <div class="row"><div class="col-auto" style="font-size:1.25rem;">
    <span style="color:#66c2ff;">Last press at:</span>
    <span id="rbLastPressAt" style="color:green; font-weight:bold;">-</span>
  </div></div>
  <div class="row"><div class="col-auto" style="font-size:1.25rem;">
    <span style="color:#66c2ff;">Sequence playing at last press:</span>
    <span id="rbLastSong" style="color:green; font-weight:bold;">-</span>
  </div></div>

  <div class="row"><div class="col-auto">
    <button type="button" class="btn btn-primary" onclick="rbTestPress()">Test Press</button>
  </div></div>

  <div class="row"><div class="col-md">
    <h4>Today's presses</h4>
    <table class="table">
      <thead><tr><th>Time</th><th class="rb-seq-col">Sequence</th></tr></thead>
      <tbody id="rbPressLog"><tr><td colspan="2">Loading...</td></tr></tbody>
    </table>
  </div></div>

</div>
</div>
