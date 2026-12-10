// Free Workers.dev mirror for networks where *.pages.dev is blocked.
// The Worker proxies GET/HEAD to the current Pages production deployment.
export default {
  async fetch(request) {
    if (request.method !== "GET" && request.method !== "HEAD") {
      return new Response("Method Not Allowed", {
        status: 405,
        headers: { allow: "GET, HEAD" },
      });
    }

    const target = new URL(request.url);
    target.protocol = "https:";
    target.hostname = "star03-hub.pages.dev";

    const headers = new Headers();
    for (const name of [
      "accept",
      "accept-language",
      "range",
      "if-none-match",
      "if-modified-since",
      "user-agent",
    ]) {
      const value = request.headers.get(name);
      if (value) headers.set(name, value);
    }
    headers.set("accept-encoding", "identity");

    const upstream = await fetch(target.toString(), {
      method: request.method,
      headers,
      redirect: "manual",
    });

    const out = new Headers(upstream.headers);
    out.set("x-star03-mirror", "pages.dev");
    return new Response(upstream.body, {
      status: upstream.status,
      statusText: upstream.statusText,
      headers: out,
    });
  },
};
