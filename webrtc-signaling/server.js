const WebSocket = require("ws");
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

console.log("Signaling WebSocket listening on ws://0.0.0.0:8080");
