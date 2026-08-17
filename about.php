  <style>[data-bs-theme="dark"] #aboutBox { border-color: var(--bs-border-color); }</style>
  <div style="margin:0 auto;"> <br />
    <fieldset id="aboutBox" style="padding: 10px; border: 2px solid #000;">
      <legend>Relay Button Plugin Info</legend>
      <div style="overflow: hidden; padding: 10px;">
        <p>
          Wire a momentary push-button to a GPIO input, and up to two relay
          modules to two GPIO outputs. Configure the button's input on FPP's own
          <a href="gpio.php">GPIO Input Setup</a> page and set its action to
          <b>Relay Button Trigger</b> - that's the command this plugin registers.
        </p>
        <p>
          On each press, both relays close together, each for its own configured
          hold duration
          (see <a href="plugin.php?plugin=fpp-plugin-RelayButton&page=content.php">Settings</a>),
          the song playing at that moment is logged, and the
          <a href="plugin.php?plugin=fpp-plugin-RelayButton&page=status.php">dashboard</a>
          shows today's press count, a countdown for each relay until it opens, and
          a log of recent presses. A daily summary email goes out using FPP's own
          configured outbound mail (Settings &rarr; Email).
        </p>
        <div id='credits'>
          <b>Relay Button Plugin</b><br />
          <br />
        </div>
      </div>
    </fieldset>
  </div>
