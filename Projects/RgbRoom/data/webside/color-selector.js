import iro from 'https://cdn.jsdelivr.net/npm/@jaames/iro@5/+esm';
import { wsClient } from './websocket-client.js';

class ColorSelector extends HTMLElement {
    constructor() {
        super();
        this.attachShadow({ mode: 'open' });
        this.channelId = 255;
        this.elementId = 255;
        this.waitingForResponse = false;

        this.shadowRoot.innerHTML = `
            <style>
                .picker {
                    width: 220px;
                }
            </style>
            <div class="picker"></div>
        `;

        this.pickerElement = this.shadowRoot.querySelector(".picker");
        this.picker = null;
        this.isUpdatingFromMessage = false;
    }

    connectedCallback() {
        this.channelId = (parseInt(this.getAttribute("channel-id"), 10) || 0) & 0xFF;
        this.elementId = (parseInt(this.getAttribute("element-id"), 10) || 0) & 0xFF;

        wsClient.registerElement(this.channelId, this);

        this.picker = new iro.ColorPicker(this.pickerElement, {
            width: 220,
            color: "#000000",
            layout: [
                { component: iro.ui.Wheel },
                {
                    component: iro.ui.Slider,
                    options: {
                        sliderType: "value",
                    }
                }
            ]
        });

        this.picker.on("input:change", (color) => {

            if (this.isUpdatingFromMessage) {
                return;
            }
            if (this.waitingForResponse) {
                return;
            }

            const { r, g, b } = color.rgb;
            wsClient.sendOverChannel(this.channelId, this.elementId, new Uint8Array([r, g, b]));
            if (wsClient.readyState === WebSocket.OPEN) {
                this.waitingForResponse = true;
            }
            
        });
    }

    handleMessage(data) {
        if (!this.picker) {
            return;
        }
        
        const r = data[0];
        const g = data[1];
        const b = data[2];

        this.isUpdatingFromMessage = true;
        this.picker.color.rgb = { r, g, b };
        this.isUpdatingFromMessage = false;
        this.waitingForResponse = false;
    }
}
window.customElements.define('color-selector', ColorSelector);