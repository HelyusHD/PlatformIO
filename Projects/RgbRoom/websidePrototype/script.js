class TestWsData {
  constructor(channelId = 0, a = 0, b = 0) {
    this.buffer = new Uint8Array(3);
    this.buffer[0] = channelId;
    this.buffer[1] = a;
    this.buffer[2] = b;
  }

  static fromBuffer(buffer) {
    const view = new Uint8Array(buffer);
    return new TestWsData(view[0], view[1], view[2]);
  }

  get channelId() {
    return this.buffer[0];
  }

  get a() {
    return this.buffer[1];
  }

  get b() {
    return this.buffer[2];
  }

  toBuffer() {
    return this.buffer;
  }
}

function hexToRgb(hex) {
  const clean = hex.replace("#", "");
  return {
    r: parseInt(clean.substring(0, 2), 16),
    g: parseInt(clean.substring(2, 4), 16),
    b: parseInt(clean.substring(4, 6), 16),
  };
}


let ws;

// all channel ids that exist on this page
const existingChannelIds = [1,2,3];
function sendChannelList() {
  if (ws && ws.readyState === WebSocket.OPEN) {
    // first byte = message type
    // 0 = channel registration
    // following bytes = channel ids
    const msg = new Uint8Array(1 + existingChannelIds.length);
    const targetChannelId = 0; // defines this as a FirstConnectionHeader message
    msg[0] = targetChannelId;

    existingChannelIds.forEach((channelId, index) => {
      msg[index + 1] = channelId;
    });

    ws.send(msg);
    console.log("Sent channel list:", existingChannelIds);
  }
}

function blinkButton(id, channelId) {
  const btn = document.querySelector(
    `button[id="${id}"][data-channel="${channelId}"]`
  );
  if (!btn) return;

  btn.classList.add("blink");

  // remove class after animation so it can be triggered again
  setTimeout(() => {
    btn.classList.remove("blink");
  }, 500); // matches animation duration (0.5s * 1)
}

const colorPicker = document.getElementById("colorPicker");
const colorHex = document.getElementById("colorHex");

colorPicker.addEventListener("input", () => {
  const { r, g, b } = hexToRgb(colorPicker.value);

  if (ws && ws.readyState === WebSocket.OPEN) {
    const data = new Uint8Array([3, r, g, b]);
    ws.send(data);
  }
  console.log("selected color:", colorPicker.value);
});

function connectWebSocket() {
  ws = new WebSocket(`ws://${window.location.host}/ws`);
  ws.binaryType = "arraybuffer";

  ws.onopen = () => {
    console.log("WebSocket connected");
    sendChannelList();
  };

  ws.onmessage = (event) => {
    console.log("Received:", event.data);
    const view = new Uint8Array(event.data);
    if (view[0] === 1 || view[0] === 2) {
      const data = TestWsData.fromBuffer(event.data);
      console.log(data.channelId,data.a, data.b);
      blinkButton(data.a, data.channelId);
    } else if (view[0] === 3) {
      const r = view[1];
      const g = view[2];
      const b = view[3];
      const hex = `#${r.toString(16).padStart(2, "0")}${g
        .toString(16)
        .padStart(2, "0")}${b.toString(16).padStart(2, "0")}`;
      colorHex.textContent = `Selected Color: ${hex}`;
      colorPicker.value = hex;
    }else {
      console.log("not defined channel listener for channel ID ", view[0]);
    }
  };

  ws.onclose = () => {
    console.log("WebSocket disconnected");
  };

  ws.onerror = (err) => {
    console.log("WebSocket error", err);
  };
}

function sendButtonPress(id, channelId) {
  if (ws && ws.readyState === WebSocket.OPEN) {
    const targetChannelId = channelId;

    //header + payload
    const stream = new TestWsData(targetChannelId, id, id).toBuffer()

    ws.send(stream);
  }
}

window.onload = () => {
  connectWebSocket();
};

document.querySelectorAll("button").forEach(btn => {
  const buttonId = Number(btn.id);
  const channelId = Number(btn.dataset.channel);
  btn.addEventListener("click", () => sendButtonPress(buttonId, channelId));
});