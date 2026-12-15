import { wsClient } from './websocket-client.js';

class BlinkButton extends HTMLElement {
    constructor() {
        super(); // Always call super() first in the constructor. Allows us to access 'this' and use it as a custom element.
        this.attachShadow({ mode: 'open' }); // Attach a shadow DOM tree to this instance. 'open' allows external JavaScript to access the shadow DOM via the 'shadowRoot' property.
        this.channelId = 255; // channel defines data type
        this.elementId = 255; // Id defines the specific element, e.g. which button

        this.shadowRoot.innerHTML = `
            <style>
                .blink {
                animation: blinkAnim 0.3s ease-in-out 3;
                }

                @keyframes blinkAnim {
                0%   { background-color: inherit; }
                50%  { background-color: limegreen; }
                100% { background-color: inherit; }
                }
            </style>
            <div class="test"></div>
            <button class="button"></button>
        `; // Set the inner HTML of the shadow root, which includes styles and content for the custom element.
        this.btn = this.shadowRoot.querySelector(".button");
    }
    connectedCallback() {
        // Get the 'channel-id' / element-id attribute, parse it as an integer, default to 0 if not provided, and ensure it's within the range of 0-255 by applying a bitwise AND with 0xFF.
        // Has to be called in connectedCallback to ensure that the element is fully connected to the DOM and its attributes are accessible.
        this.channelId = (parseInt(this.getAttribute("channel-id"), 10) || 0) & 0xFF;
        this.elementId = (parseInt(this.getAttribute("element-id"), 10) || 0) & 0xFF;
        console.log('Test element added to the page.');
        this.btn.textContent = "Channel ID: " + this.channelId + ", Element ID: " + this.elementId;

        // Register this element with the WebSocket client, associating it with the specified channel ID.
        // This allows the WebSocket client to route incoming messages to this element based on the channel ID.
        wsClient.registerElement(this.channelId, this);
        this.btn.addEventListener("click", () => {
            console.log("Clicked channel", this.channelId);
            wsClient.sendOverChannel(this.channelId, this.elementId, new Uint8Array([this.elementId])); // Send a message over the WebSocket connection on the specified channel, with the element ID as the payload.
        });
    }

    // dealing with data for this channel
    // already a Uint8Array
    handleMessage(data) {
        console.log(`${this} received message:`, data);
        this.btn.classList.remove("blink");
        void this.btn.offsetWidth;
        this.btn.classList.add("blink");
    }
}
window.customElements.define('blink-button', BlinkButton);