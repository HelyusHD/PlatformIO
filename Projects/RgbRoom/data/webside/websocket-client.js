class WebSocketClient {
    constructor(url) {
        this.url = url; // Store the WebSocket server URL
        this.ws = null;
        this.reconnectAttempts = 0;
        this.maxReconnectAttempts = 5;
        this.reconnectDelay = 3000; // 3 seconds
        // A Map to store registered elements by their channel ID. This allows us to easily retrieve the corresponding element when a message is received for a specific channel.
        this.registeredChannels = new Map();
    }

    connect() {
        this.ws = new WebSocket(this.url);
        this.ws.binaryType = "arraybuffer";

        this.ws.onopen = () => {
            console.log('WebSocket connected');
            this.reconnectAttempts = 0;
            this.sendChannelList(); // Send the list of registered channels to the server upon connection. This allows the server to know which channels this client is interested in and route messages accordingly.
        };

        this.ws.onmessage = (event) => {
            console.log('Message received:', event.data);
            this.onMessage(event.data);
            this.handleMessage(event.data);
        };

        this.ws.onerror = (error) => {
            console.error('WebSocket error:', error);
            this.onError(error);
        };

        this.ws.onclose = () => {
            console.log('WebSocket disconnected');
            this.attemptReconnect();
        };
    }

    send(data) {
        if (this.ws && this.ws.readyState === WebSocket.OPEN) {
            this.ws.send(JSON.stringify(data));
        } else {
            console.warn('WebSocket is not open');
        }
    }

    attemptReconnect() {
        if (this.reconnectAttempts < this.maxReconnectAttempts) {
            this.reconnectAttempts++;
            console.log(`Reconnecting... (${this.reconnectAttempts}/${this.maxReconnectAttempts})`);
            setTimeout(() => this.connect(), this.reconnectDelay);
        }
    }

    close() {
        if (this.ws) {
            this.ws.close();
        }
    }

    onMessage(data) {
        // Override this method to handle messages
    }

    onError(error) {
        // Override this method to handle errors
    }

    // gets called on incomming ws messages
    handleMessage(data) {
        // handle incoming messages
        if (!(data instanceof ArrayBuffer)) {
            console.warn("Received non-binary data:", data);
            return;
        }
        const view = new Uint8Array(data);
        if (view.length === 0) {
            console.warn("Received empty message");
            return;
        }

        const channelId = view[0];
        const elementId = view[1];
        console.log(`Received message for channel ID: ${channelId}, element ID: ${elementId}`);
        const registeredChannel = this.registeredChannels.get(channelId);
        if (registeredChannel) {
            console.log("Found registered channel:", channelId);
            let counter = 0;
            registeredChannel.forEach(element => {
                if (typeof element.handleMessage === "function") {
                    if (elementId === 0 || elementId === element.elementId) { // Check if the message is for this specific element or for all elements in the channel
                        element.handleMessage(view.slice(2)); // Pass the payload (excluding the channel ID) to the element's handleMessage method
                        counter++;
                    }
                } else {
                    console.warn("Registered element does not have a handleMessage method:", element);
                }
            });
            console.log(`Routed message to ${counter} element(s) registered for channel ID: ${channelId}`);
        } else {
            console.warn("No registered channel for channel ID:", channelId);
        }
    }

    registerElement(channelId, element) {
        if (!this.registeredChannels.has(channelId)) {
            this.registeredChannels.set(channelId, []);
        }
        this.registeredChannels.get(channelId).push(element);
        console.log("Registered element", element, "with channelId:", channelId);
    }

    sendChannelList() {
        if (this.ws && this.ws.readyState === WebSocket.OPEN) {
            // first byte = message type
            // 0 = channel registration
            // following bytes = channel ids
            const existingChannelIds = Array.from(this.registeredChannels.keys());
            const msg = new Uint8Array(2 + existingChannelIds.length);
            const targetChannelId = 0; // defines this as a FirstConnectionHeader message
            msg[0] = targetChannelId;
            msg[1] = 0; // Placeholder for element ID

            existingChannelIds.forEach((channelId, index) => {
                msg[index + 2] = channelId;
            });

            this.ws.send(msg);
            console.log("Sent channel list:", existingChannelIds);
        }
    }
    sendOverChannel(channelId, elementId, data) {
        if (this.ws && this.ws.readyState === WebSocket.OPEN) {
            const msg = new Uint8Array(2 + data.length);
            msg[0] = channelId;
            msg[1] = elementId;
            msg.set(data, 2); // Copy the data into the message starting from index 2
            console.log(`Sent data over channel ${channelId} to elementId ${elementId}:`, data);
            this.ws.send(msg);
            
        } else {
            console.warn('WebSocket is not open');
        }
    }
}

export const wsClient = new WebSocketClient(`ws://${window.location.host}/ws`);