const gon = (p) => { const tu = p.startsWith('/'), r = []; for (const x of p.split(/[\\/]+/)) if (x === '..') r.pop(); else if (x && x !== '.') r.push(x); return (tu ? '/' : '') + r.join('/'); };
export const join = (...a) => gon(a.join('/'));
export const resolve = (...a) => { let r = ''; for (const x of a) r = x.startsWith('/') ? x : `${r}/${x}`; return gon(r); };
export const dirname = (p) => gon(p).replace(/\/[^/]*$/, '') || '/';
export const basename = (p) => gon(p).split('/').at(-1);
export default { join, resolve, dirname, basename };
