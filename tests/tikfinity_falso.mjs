// Alertatron by DarthPoti - TikFinity falso: WebSocket en 127.0.0.1:21213 que
// manda eventos como la app de escritorio de TikFinity. Necesita "ws" (npm).
import { WebSocketServer } from "ws";
const wss = new WebSocketServer({ host: "127.0.0.1", port: 21213 });
const ev = [
	{ event: "roomUser", data: { viewerCount: 12 } },
	{ event: "follow", data: { uniqueId: "nuevo1", nickname: "Nuevo Uno", msgId: "f1" } },
	{ event: "gift", data: { uniqueId: "rico", nickname: "Rico", giftType: 1, repeatEnd: false, repeatCount: 2, diamondCount: 1, giftName: "Rose", msgId: "g1" } },
	{ event: "gift", data: { uniqueId: "rico", nickname: "Rico", giftType: 1, repeatEnd: true, repeatCount: 5, diamondCount: 1, giftName: "Rose", msgId: "g2" } },
	{ event: "like", data: { uniqueId: "fan", likeCount: 15 } },
	{ event: "share", data: { uniqueId: "fan", nickname: "Fan", msgId: "s1" } },
	{ event: "subscribe", data: { uniqueId: "sub", nickname: "Suscrito", subMonth: 3, msgId: "u1" } },
	{ event: "chat", data: { uniqueId: "fan", comment: "hola" } },
];
wss.on("connection", (ws) => {
	console.log("Alertatron conectado");
	ev.forEach((e, i) => setTimeout(() => ws.send(JSON.stringify(e)), 1500 + i * 300));
});
