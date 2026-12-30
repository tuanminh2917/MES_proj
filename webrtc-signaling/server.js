// server.js
const WebSocket = require("ws");
const os = require("os");
const wss = new WebSocket.Server({ port: 8080 });

wss.on("connection", (ws) => {
  ws.on("message", (data) => {
    // Chuyển tiếp JSON (SDP / ICE) sang các peer khác đang kết nối
    for (const client of wss.clients) {
      if (client !== ws && client.readyState === WebSocket.OPEN) {
        client.send(data.toString());
      }
    }
  });
});

const ipAddresses = Object.values(os.networkInterfaces())
  .flat()
  .filter((network) => network && network.family === "IPv4" && !network.internal)
  .map((network) => network.address);

console.log(
  ipAddresses.length
    ? `Signaling WebSocket listening on ${ipAddresses.map((ip) => `ws://${ip}:8080`).join(", ")}`
    : "Signaling WebSocket listening, but no non-internal IPv4 address was found."
);
