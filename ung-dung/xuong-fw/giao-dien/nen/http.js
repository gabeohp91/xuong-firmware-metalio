// "Máy chủ" của máy ảo: trang nói chuyện với nó qua postMessage thay cho cổng mạng.
export const createServer = (xu) => {
  globalThis.nhanYeuCau = (duong, than, tra) => {
    const dau = {}, nghe = {}, r = { setHeader: (k, v) => { dau[k] = v; }, writeHead(m) { r.ma = m; return r; }, end: (b) => tra(r.ma ?? 200, dau, b) };
    xu({ url: duong, method: than === undefined ? 'GET' : 'POST', headers: { host: '127.0.0.1:1' }, on: (k, f) => { nghe[k] = f; } }, r);
    if (than !== undefined) { nghe.data?.(than); nghe.end?.(); }
  };
  return { listen: (_, __, xong) => xong?.(), address: () => ({ port: 0 }) };
};
export default { createServer };
