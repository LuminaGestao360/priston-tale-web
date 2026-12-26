"""Fotos de teste dos mapas sem abrir o jogo (precisa de moderngl e EGL): python3 ver.py o_fore-1 [pasta]"""
import sys, os, struct, numpy as np, moderngl
from PIL import Image
import motor, gerar
VS = '''#version 330
in vec3 p; in vec2 t; in vec2 q; in vec4 c; uniform mat4 M; uniform vec3 eye; out vec2 uv,u2; out vec4 col; out float d;
void main(){ gl_Position=M*vec4(p,1); uv=t; u2=q; col=c; d=distance(p,eye);} '''
FS = '''#version 330
in vec2 uv,u2; in vec4 col; in float d; uniform sampler2D s; uniform sampler2D s2; uniform int dois; uniform vec3 fog; uniform float dens; uniform vec3 tint; uniform float cut; uniform float transp; uniform float base; out vec4 o;
void main(){ vec4 x=texture(s,uv); if(x.a<cut) discard; vec3 k=min(col.rgb,vec3(1)); vec3 c=x.rgb*k; if(dois==1) c=mix(c,texture(s2,u2).rgb*k,clamp(col.a,0,1)); c+=max(col.rgb-1,0); float f=1-exp(-max(d-base,0)*dens); o=vec4(mix(c*tint,fog,f),x.a*(1-transp));} '''


def olha(eye, at):
    eye, at = np.array(eye, float), np.array(at, float); f = at - eye; f /= np.linalg.norm(f); up = np.array([0, 1, 0.]) if abs(f[1]) < .999 else np.array([0, 0, 1.])
    s = np.cross(up, f); s /= np.linalg.norm(s); u = np.cross(f, s); m = np.eye(4); m[0, :3], m[1, :3], m[2, :3] = s, u, f; m[:3, 3] = -m[:3, :3] @ eye; return m


def persp(fov, asp, n=12, f=30000):
    t = 1 / np.tan(np.radians(fov) / 2); m = np.zeros((4, 4)); m[0, 0], m[1, 1], m[2, 2], m[2, 3], m[3, 2] = t / asp, t, (f + n) / (f - n), -2 * f * n / (f - n), 1; return m


class Cena:
    ctx = None; tex = {}
    def __init__(s, G):
        if Cena.ctx is None: Cena.ctx = moderngl.create_standalone_context(backend='egl'); Cena.prog = Cena.ctx.program(vertex_shader=VS, fragment_shader=FS)
        c = s.c = Cena.ctx; por = {}
        for m, P, a, b, k, al in G:
            key = motor.material(m); por.setdefault(key, []).append((P, a, a if b is None else b, k, al))
        A, s.it, n0 = [], [], 0
        for (raw, blob), L in por.items():
            v = [np.concatenate([l[i].reshape(-1, l[i].shape[-1]) if i < 4 else l[4].reshape(-1, 1) for l in L]) for i in range(5)]
            v = np.concatenate(v, 1).astype('f4'); A.append(v); no = [x.decode('latin1') for x in blob.split(b'\0')[:-1]][::2]
            g = lambda o, f='<I': struct.unpack_from(f, raw, o)[0]
            s.it.append((g(144, '<f'), no, g(108), n0, len(v), g(116))); n0 += len(v)
        s.vb = c.buffer(np.concatenate(A).tobytes()); s.vao = c.vertex_array(Cena.prog, [(s.vb, '3f 2f 2f 3f 1f'.replace('3f 1f', '4f'), 'p', 't', 'q', 'c')]); s.it.sort(key=lambda t: t[0])

    def t(s, n):
        if n not in Cena.tex:
            im = gerar.imagem(n) or Image.new('RGBA', (2, 2), (255, 0, 255, 255)); t = s.c.texture(im.size, 4, im.tobytes()); t.build_mipmaps(); t.filter = (moderngl.LINEAR_MIPMAP_LINEAR, moderngl.LINEAR); t.anisotropy = 4; Cena.tex[n] = t
        return Cena.tex[n]

    def foto(s, M, eye, w, h, fog=(.5, .5, .5), dens=0, tint=(1, 1, 1), sky=None, base=400, ss=1):
        c = s.c; fb = c.simple_framebuffer((w * ss, h * ss)); fb.use(); c.enable(moderngl.DEPTH_TEST | moderngl.BLEND); fb.clear(*(sky or fog), 1, depth=1); p = Cena.prog
        c.blend_func = moderngl.SRC_ALPHA, moderngl.ONE_MINUS_SRC_ALPHA; p['M'].write(M.T.astype('f4').tobytes()); p['eye'] = tuple(map(float, eye)); p['fog'] = fog; p['dens'] = dens; p['tint'] = tint; p['s2'] = 1; p['base'] = base
        for tr, no, op, a, n, bl in s.it:
            if not no: continue
            s.t(no[0]).use(0); p['dois'] = int(len(no) > 1 and no[1].startswith(motor.PRE)); 
            if len(no) > 1: s.t(no[1]).use(1)
            p['cut'] = .35 if op else 0; p['transp'] = tr; fb.depth_mask = tr <= .2; s.vao.render(moderngl.TRIANGLES, n, first=a)
        fb.depth_mask = True; im = Image.frombytes('RGB', (w * ss, h * ss), fb.read(components=3)).transpose(Image.FLIP_TOP_BOTTOM); fb.release()
        return im.resize((w, h), Image.LANCZOS) if ss > 1 else im


def album(nome, m, G, pasta):
    c = Cena(G); t = m.t; k = t['clima']; fog = tuple(k['nevoa']); dens = k['dens'] + k.get('banco', 0) * .3
    W, H = 640, 400; im = Image.new('RGB', (W * 3, H * 2))
    cx, cz = m.x0 + m.nx * 32, m.z0 + m.nz * 32; R = max(m.nx, m.nz) * 32
    eye = (cx - R * .5, R * 1.35, cz - R * 1.25); im.paste(c.foto(persp(48, W / H, 50) @ olha(eye, (cx, -200, cz)), eye, W, H, fog, 0), (0, 0))
    pts = [t['inicio']] + [c_[len(c_) // 2] for c_ in t['caminhos']] + [c_[-1] for c_ in t['caminhos']]
    fim = [t['caminhos'][0][1]] + [(0, 0)] * 9
    for q in range(5):
        x, z = pts[q % len(pts)]; ax, az = fim[q] if q == 0 else (pts[(q + 1) % len(pts)]); d = np.array([ax - x, az - z], float); n = np.hypot(*d); d = d / n if n > 1 else np.array([1., 0])
        y = float(m.alt(x, z)); eye = (x - d[0] * 420, max(y, float(m.alt(x - d[0] * 420, z - d[1] * 420))) + 190, z - d[1] * 420)
        im.paste(c.foto(persp(50, W / H) @ olha(eye, (x + d[0] * 300, y + 60, z + d[1] * 300)), eye, W, H, fog, dens, tuple(k['tinta'])), ((q + 1) % 3 * W, (q + 1) // 3 * H))
    im.save(os.path.join(pasta, nome + '.jpg'), quality=88)


if __name__ == '__main__':
    pasta = sys.argv[2] if len(sys.argv) > 2 else '/tmp/p/v'; os.makedirs(pasta, exist_ok=True)
    for n in sys.argv[1].split(','):
        m, G = gerar.monta(n); album(n, m, G, pasta); print(n, m.nx, m.nz, sum(len(g[1]) for g in G), 'faces')
