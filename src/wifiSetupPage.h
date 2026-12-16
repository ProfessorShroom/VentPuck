// Copyright © Charlie Howard 2026 All rights reserved
#pragma once

static const char WIFI_SETUP_PAGE[] = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>VentPuck Wi-Fi setup</title>
<style>
*{box-sizing:border-box}
body{margin:0 auto;padding:24px 20px;max-width:460px;background:#0d0620;color:#fff;font:17px/1.4 system-ui,sans-serif}
h1{font-size:24px;margin:0 0 4px}
h2{font-size:18px;margin:32px 0 8px}
p{margin:8px 0;color:#c9bfe0}
label{display:block;margin:16px 0 6px}
input,select,button{width:100%;padding:13px;border-radius:12px;border:1px solid #5b4790;background:#1d1238;color:#fff;font:inherit}
button{border:0;background:#7443ea;font-weight:600;margin-top:20px}
.button{display:block;padding:13px;border-radius:12px;background:#33245c;color:#fff;font-weight:600;text-align:center;text-decoration:none;margin-top:12px}
button:disabled{opacity:.5}
.plain{background:#33245c}
.show{display:flex;align-items:center;gap:10px}
.show input{width:20px;height:20px;margin:0}
li{display:flex;align-items:center;gap:12px;padding:8px 0}
li span{flex:1;overflow-wrap:anywhere}
li button{width:auto;margin:0;padding:9px 14px}
ul{list-style:none;margin:0;padding:0}
#message{min-height:24px;color:#fff}
[hidden]{display:none!important}
</style>
</head>
<body>
<main id="main">
<h1>Wi-Fi setup</h1>
<p>VentPuck only uses Wi-Fi to check for updates. It can't use 5 GHz networks.</p>
<form id="form">
<label for="network">Network</label>
<select id="network"></select>
<div id="nameBox" hidden>
<label for="name">Network name</label>
<input id="name" maxlength="32" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false">
</div>
<label for="password">Password</label>
<input id="password" type="password" maxlength="64" autocapitalize="none" autocorrect="off" autocomplete="off" spellcheck="false">
<label class="show"><input id="show" type="checkbox">Show password</label>
<button id="save">Save network</button>
</form>
<p id="message" role="status"></p>
<h2>Saved networks</h2>
<ul id="saved"></ul>
<h2>Log</h2>
<div id="logBox" hidden>
<a id="log" class="button" href="/log" download="ventpuck.log">Download log</a>
<p>If nothing downloads, stay on VentPuck's Wi-Fi and open 192.168.4.1 in your normal browser.</p>
<p>The log includes your Wi-Fi name and nearby Bluetooth devices, so be careful where you share it.</p>
</div>
<p id="noLog">There's no log yet. Turn on SD logging in the VentPuck menu. It needs an SD card.</p>
<button id="finish" class="plain" type="button">Finish and restart VentPuck</button>
</main>
<main id="done" hidden>
<h1>All done</h1>
<p>VentPuck is restarting. You can close this page.</p>
<p>To get updates automatically, turn on Auto update in the VentPuck menu.</p>
</main>
<script>
const $ = id => document.getElementById(id);
const say = text => { $("message").textContent = text; };

async function call(path, data) {
  const options = data ? {method: "POST", body: new URLSearchParams(data)} : {};
  const reply = await fetch(path, options);
  if (!reply.ok) throw new Error(await reply.text());
  return reply;
}

function failed(error) {
  say(error instanceof TypeError ? "Lost the connection to VentPuck. Check you're still on its Wi-Fi." : error.message);
}

function pickNetwork() {
  $("nameBox").hidden = $("network").value !== "";
}

function showSaved(state) {
  $("saved").replaceChildren(...state.saved.map(ssid => {
    const row = document.createElement("li");
    const name = document.createElement("span");
    const remove = document.createElement("button");
    name.textContent = ssid;
    remove.textContent = "Remove";
    remove.className = "plain";
    remove.setAttribute("aria-label", "Remove " + ssid);
    remove.onclick = async () => {
      remove.disabled = true;
      try {
        await call("/remove", {ssid});
        say("Removed " + ssid);
        await load();
      } catch (error) {
        remove.disabled = false;
        failed(error);
      }
    };
    row.append(name, remove);
    return row;
  }));
  if (!state.saved.length) {
    const row = document.createElement("li");
    row.textContent = "None yet";
    $("saved").append(row);
  }
}

async function load() {
  const state = await (await call("/state")).json();
  showSaved(state);
  $("logBox").hidden = !state.log;
  $("noLog").hidden = !!state.log;
  $("log").textContent = "Download log (" + (state.log / 1048576).toFixed(1) + " MB)";
  if (!$("network").options.length) {
    for (const network of state.networks) $("network").add(new Option(network, network));
    $("network").add(new Option("Type the name...", ""));
    pickNetwork();
  }
}

$("network").onchange = pickNetwork;
$("show").onchange = () => { $("password").type = $("show").checked ? "text" : "password"; };

$("form").onsubmit = async event => {
  event.preventDefault();
  const ssid = $("network").value || $("name").value;
  $("save").disabled = true;
  say("Saving...");
  try {
    await call("/save", {ssid, password: $("password").value});
    $("password").value = "";
    say("Saved " + ssid);
    await load();
  } catch (error) {
    failed(error);
  }
  $("save").disabled = false;
};

$("finish").onclick = async () => {
  try {
    await call("/finish", {now: 1});
    $("main").hidden = true;
    $("done").hidden = false;
  } catch (error) {
    failed(error);
  }
};

load().catch(failed);
</script>
</body>
</html>
)HTML";
