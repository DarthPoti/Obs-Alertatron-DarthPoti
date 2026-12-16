// Alertatron by DarthPoti - Kick falso para probar el rele en local
// (token de app, canales, suscripciones, clave publica y webhooks firmados).
// Uso: node test/kick-falso.mjs  (escucha en 127.0.0.1:8788)
import http from "node:http";
import crypto from "node:crypto";

const { publicKey, privateKey } = crypto.generateKeyPairSync("rsa", { modulusLength: 2048 });
const pem = publicKey.export({ type: "spki", format: "pem" });
export const subs = [];

const srv = http.createServer(async (req, res) => {
	const url = new URL(req.url, "http://x");
	let body = "";
	for await (const c of req) body += c;
	const send = (code, obj) => { res.writeHead(code, { "content-type": "application/json" }); res.end(JSON.stringify(obj)); };
	if (url.pathname === "/oauth/token") return send(200, { access_token: "tok-app", expires_in: 3600 });
	if (url.pathname === "/public/v1/public-key") return send(200, { data: { public_key: pem } });
	// /enviar?tipo=...&mala=1 : manda un webhook firmado al rele
	if (url.pathname === "/enviar") {
		const tipo = url.searchParams.get("tipo");
		const cuerpo = body;
		const id = "01TEST" + Date.now();
		const ts = new Date().toISOString();
		const firma = crypto.sign("sha256", Buffer.from(`${id}.${ts}.${cuerpo}`), privateKey).toString("base64");
		const r = await fetch("http://127.0.0.1:8787/kick/webhook", {
			method: "POST",
			headers: {
				"Kick-Event-Message-Id": id, "Kick-Event-Message-Timestamp": ts,
				"Kick-Event-Signature": url.searchParams.get("mala") ? firma.replace(/^./, "A") : firma,
				"Kick-Event-Type": tipo, "Kick-Event-Version": "1",
			},
			body: cuerpo,
		});
		return send(200, { status: r.status });
	}
	if (req.headers.authorization !== "Bearer tok-app") return send(401, { message: "no" });
	if (url.pathname === "/public/v1/channels") {
		const slug = url.searchParams.get("slug");
		if (slug === "noexiste") return send(200, { data: [] });
		return send(200, { data: [{ broadcaster_user_id: 4242, slug }] });
	}
	if (url.pathname === "/public/v1/events/subscriptions" && req.method === "GET")
		return send(200, { data: subs });
	if (url.pathname === "/public/v1/events/subscriptions" && req.method === "POST") {
		const j = JSON.parse(body);
		for (const e of j.events) subs.push({ broadcaster_user_id: j.broadcaster_user_id, event: e.name, id: "s" + subs.length });
		return send(200, { data: j.events.map((e) => ({ name: e.name, version: 1, subscription_id: "x" })) });
	}
	send(404, {});
});
srv.listen(8788, "127.0.0.1");
