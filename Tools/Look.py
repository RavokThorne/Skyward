"""Import the painted textures and models, then author every surface material.  UnrealEditor-Cmd Skyward.uproject -run=pythonscript -script=Tools/Look.py -AllowCommandletRendering
SKY_LOOK=tex,mat,kit limits the work. Assets live in /Game/Sky/Look and are rebuilt from Art/ and this file."""
import os, unreal as u
from pathlib import Path
edit, lib, tools = u.MaterialEditingLibrary, u.EditorAssetLibrary, u.AssetToolsHelpers.get_asset_tools(); ROOT = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())); ART = Path(os.environ.get("SKY_ART") or ROOT / "Art"); D = "/Game/Sky/Look"; do = os.environ.get("SKY_LOOK", "tex,mat,kit").split(",")
P, CO, ST = u.MaterialProperty, u.CustomMaterialOutputType, u.MaterialSamplerType


def bring(f, dest):
    t = u.AssetImportTask(); t.filename, t.destination_path, t.automated, t.replace_existing, t.save = str(f), dest, True, True, False; tools.import_asset_tasks([t]); return list(t.get_objects())


if "tex" in do:
    for f in sorted((ART / "Textures").glob("*.png")):
        t = next(a for a in bring(f, D + "/Tex") if isinstance(a, u.Texture2D)); k = f.stem.split("_")[1]; t.set_editor_property("srgb", k == "C"); T = u.TextureCompressionSettings
        t.set_editor_property("compression_settings", T.TC_NORMALMAP if k == "N" else T.TC_BC7 if k == "C" else T.TC_MASKS); lib.save_loaded_asset(t, False); u.log("SKY_LOOK tex " + f.stem)
tex = lambda n: u.load_asset(f"{D}/Tex/{n}")

# Shared shader helpers. Triplanar normals come out in world space, so no mesh needs tangents.
HELP = """
struct Paint {
 float3 un(float4 t){ float3 n; n.xy=t.xy*2-1; n.z=sqrt(saturate(1-dot(n.xy,n.xy))); return n; }
 float2 turn(float2 p){ return float2(p.x*.7986-p.y*.6018, p.x*.6018+p.y*.7986); }
 float3 hue(float3 c,float a){ return lerp(c, c.gbr, a); }
 void sides(Texture2D C,Texture2D M,Texture2D B,SamplerState S,float3 p,float3 N,float s,out float3 c,out float3 m,out float3 n){
  float3 w=pow(abs(N),4); w/=(w.x+w.y+w.z); float2 a=float2(p.y,-p.z)/s, b=float2(p.x,-p.z)/s, t=p.xy/s;
  c=Texture2DSample(C,S,a).rgb*w.x+Texture2DSample(C,S,b).rgb*w.y+Texture2DSample(C,S,t).rgb*w.z;
  m=Texture2DSample(M,S,a).rgb*w.x+Texture2DSample(M,S,b).rgb*w.y+Texture2DSample(M,S,t).rgb*w.z;
  float3 x=un(Texture2DSample(B,S,a)), y=un(Texture2DSample(B,S,b)), z=un(Texture2DSample(B,S,t));
  n=normalize(N + float3(0,x.x,-x.y)*w.x + float3(y.x,0,-y.y)*w.y + float3(z.x,z.y,0)*w.z); }
}; Paint q;
"""
MEADOW = """
float3 big=Texture2DSample(Z,ZSampler,P.xy/9200).rgb, mid=Texture2DSample(Z,ZSampler,P.yx/2300+.37).rgb;
float3 tone=lerp(float3(.62,.86,.72),float3(1.42,1.16,.62),smoothstep(.15,.85,big.r*.62+mid.g*.38));
"""


ONLY=os.environ.get("SKY_MAT","").split()
class Mat:
    def __init__(s, name, two=False, model=None, blend=None, inst=False, world_normal=True):
        s.skip = bool(ONLY) and name not in ONLY
        if s.skip: s.m, s.name, s.y, s.memo = lib.load_asset(f"{D}/{name}"), name, -900, {}; return
        path = f"{D}/{name}"; s.m = m = lib.load_asset(path) if lib.does_asset_exist(path) else tools.create_asset(name, D, u.Material, u.MaterialFactoryNew()); edit.delete_all_material_expressions(m); s.name, s.y, s.memo = name, -900, {}
        for k, v in dict(two_sided=two, tangent_space_normal=not world_normal, used_with_instanced_static_meshes=inst, shading_model=model or u.MaterialShadingModel.MSM_DEFAULT_LIT, blend_mode=blend or u.BlendMode.BLEND_OPAQUE, used_with_nanite=name in ("Land", "Rock", "Stone", "Slate", "Gold", "Crystal")).items(): m.set_editor_property(k, v)
    def e(s, c, **kw):
        if s.skip: return None
        n = edit.create_material_expression(s.m, c, -1100, s.y); s.y += 130; [n.set_editor_property(k, v) for k, v in kw.items()]; return n
    def src(s, what):
        """P position, N normal, V vertex color, T time, U uv, R instance random, F instance fade, E eye vector, K camera, D depth; 'Tex:Name' or a color or a number."""
        if isinstance(what, str) and what in s.memo: return s.memo[what]
        X = u
        if isinstance(what, str) and what.startswith("Tex:"): n = what[4:]; r = s.e(X.MaterialExpressionTextureObject, texture=tex(n), sampler_type=ST.SAMPLERTYPE_NORMAL if n.endswith("_N") else ST.SAMPLERTYPE_COLOR if n.endswith("_C") else ST.SAMPLERTYPE_MASKS)
        elif isinstance(what, tuple): r = s.e(X.MaterialExpressionVectorParameter, parameter_name=what[0], default_value=what[1])
        elif isinstance(what, list): r = s.e(X.MaterialExpressionScalarParameter, parameter_name=what[0], default_value=what[1])
        else: r = s.e(dict(P=X.MaterialExpressionWorldPosition, N=X.MaterialExpressionVertexNormalWS, V=X.MaterialExpressionVertexColor, T=X.MaterialExpressionTime, U=X.MaterialExpressionTextureCoordinate, R=X.MaterialExpressionPerInstanceRandom, F=X.MaterialExpressionPerInstanceFadeAmount, E=X.MaterialExpressionCameraVectorWS, K=X.MaterialExpressionCameraPositionWS, D=X.MaterialExpressionPixelDepth, O=X.MaterialExpressionObjectPositionWS)[what])
        if isinstance(what, str): s.memo[what] = r
        return r
    def code(s, body, inputs, outs, at=-500):
        """outs: {property: (name, type)}; the first one is the return value."""
        if s.skip: return None
        n = edit.create_material_expression(s.m, u.MaterialExpressionCustom, at, s.y); rows = []
        for k in inputs: c = u.CustomInput(); c.set_editor_property("input_name", k); rows.append(c)
        n.set_editor_property("inputs", rows); O = list(outs.items()); n.set_editor_property("output_type", O[0][1][1]); extra = []
        for p, (nm, ty) in O[1:]: c = u.CustomOutput(); c.set_editor_property("output_name", nm); c.set_editor_property("output_type", ty); extra.append(c)
        n.set_editor_property("additional_outputs", extra); n.set_editor_property("code", body)
        for k, w in inputs.items(): assert edit.connect_material_expressions(s.src(w), "", n, k), (s.name, k)
        for i, (p, (nm, ty)) in enumerate(O): assert edit.connect_material_property(n, "" if i == 0 else nm, p), (s.name, nm)
        return n
    def done(s):
        if s.skip: return s.m
        edit.recompile_material(s.m); assert lib.save_loaded_asset(s.m, False); u.log("SKY_LOOK mat " + s.name); return s.m


F3, F1 = CO.CMOT_FLOAT3, CO.CMOT_FLOAT1
STD = {P.MP_BASE_COLOR: ("C", F3), P.MP_NORMAL: ("Nw", F3), P.MP_ROUGHNESS: ("Ro", F1), P.MP_AMBIENT_OCCLUSION: ("Ao", F1), P.MP_SPECULAR: ("Sp", F1)}
hexl = lambda h, a=1: (lambda f: u.LinearColor(f(h >> 16 & 255), f(h >> 8 & 255), f(h & 255), a))(lambda v: ((v / 255 + .055) / 1.055) ** 2.4 if v > 10 else v / 255 / 12.92)
FOL = u.MaterialShadingModel.MSM_TWO_SIDED_FOLIAGE; MASK = u.BlendMode.BLEND_MASKED


def rocky(M, pre=""): return dict(P="P", N="N", V="V", C1=f"Tex:{M}_C", M1=f"Tex:{M}_M", B1=f"Tex:{M}_N", Z="Tex:Noise_M", CG="Tex:Meadow_C", NG="Tex:Meadow_N")


if "mat" in do:
    m = Mat("Land")          # vertex color: R paving, G soil, B shade
    m.code(HELP + MEADOW + """
float d=saturate(D/9000); float2 g=P.xy/430;
float3 ga=Texture2DSample(CG,CGSampler,g).rgb, gb=Texture2DSample(CG,CGSampler,q.turn(g)*.43+.31).rgb; float3 gm=Texture2DSample(MG,CGSampler,g).rgb;
float3 grass=lerp(ga,gb,.35+.45*d)*tone; float3 gn=q.un(Texture2DSample(NG,CGSampler,g));
float2 s=P.xy/360; float3 sc=Texture2DSample(CS,CGSampler,s).rgb, sm=Texture2DSample(MS,CGSampler,s).rgb, sn=q.un(Texture2DSample(NS,CGSampler,s));
float2 v=P.xy/640; float3 vc=Texture2DSample(CP,CGSampler,v).rgb, vm=Texture2DSample(MP,CGSampler,v).rgb, vn=q.un(Texture2DSample(NP,CGSampler,v));
float ks=smoothstep(.35,.65,V.g+(sm.b-gm.b)*.35+(mid.b-.5)*.5), kv=smoothstep(.38,.62,V.r+(vm.b-.5)*.45+(mid.g-.5)*.25);
float3 c=lerp(lerp(grass,sc,ks),vc,kv), n=lerp(lerp(gn,sn,ks),vn,kv), a=lerp(lerp(gm,sm,ks),vm,kv);
float3 top=normalize(float3(N.xy+n.xy*(1-.5*d),N.z));
float3 rc,rm,rn,ec,em,en; q.sides(C1,M1,B1,CGSampler,P,N,1700,rc,rm,rn); q.sides(C1,M1,B1,CGSampler,P.yzx*float3(1,1,1)+90,N,520,ec,em,en);
rc*=.55+.9*em.b; rc=lerp(rc,rc*float3(.72,.66,.95),saturate(-N.z*.8+.1)); rc=lerp(rc,grass*.8,smoothstep(.30,.75,N.z+mid.g*.5-.25)*.8);
float k=smoothstep(.55,.78,N.z+(rm.b-.5)*.25);
Nw=normalize(lerp(rn,top,k)); Ro=lerp(lerp(.88,.95,rm.g),a.g,k); Ao=lerp(rm.r*em.r,a.r,k)*V.b; Sp=lerp(.35,.22,k);
return lerp(rc,c,k)*lerp(.75,1,V.b);""", {**rocky("Cliff"), "D": "D", "MG": "Tex:Meadow_M", "CS": "Tex:Soil_C", "NS": "Tex:Soil_N", "MS": "Tex:Soil_M", "CP": "Tex:Paving_C", "NP": "Tex:Paving_N", "MP": "Tex:Paving_M"}, STD); m.done()
    MOSS = """
float3 c,mm,n; q.sides(C1,M1,B1,C1Sampler,P,N,SIZE,c,mm,n);
float wear=saturate(big.g*.6+mid.b*.6); c*=TINT*lerp(.80,1.12,wear);
float mo=smoothstep(.55,.85,N.z*.75+mid.g*.55-.12)*MOSSY; float3 gr=Texture2DSample(CG,C1Sampler,P.xy/430).rgb*tone; c=lerp(c,gr,mo); n=normalize(lerp(n,N+float3(q.un(Texture2DSample(NG,C1Sampler,P.xy/430)).xy,0),mo));
Nw=n; Ro=lerp(mm.g,.9,mo); Ao=mm.r; Sp=.4; return c;"""
    for name, t, size, tint, mossy in (("Rock", "Cliff", 620, "float3(1,1,1)", "1"), ("Stone", "Stone", 330, "float3(1.04,1,.95)", ".85"), ("Slate", "Stone", 260, "float3(.34,.38,.62)", ".35")):
        m = Mat(name, inst=True); m.code(HELP + MEADOW + MOSS.replace("SIZE", str(size)).replace("TINT", tint).replace("MOSSY", mossy), {k: v for k, v in rocky(t).items() if k != "V"}, STD); m.done()
    m = Mat("Gold", inst=True); m.code(HELP + "float3 c,mm,n; q.sides(C1,M1,B1,C1Sampler,P,N,170,c,mm,n); Nw=normalize(lerp(N,n,.55)); Ro=.24+.30*mm.g; Me=1; Ao=mm.r; Em=float3(.16,.075,.012)*(.4+mm.b); return lerp(float3(.72,.36,.10),float3(1,.70,.30),mm.b);", {k: v for k, v in rocky("Stone").items() if k in ("P", "N", "C1", "M1", "B1")}, {**{k: v for k, v in STD.items() if k != P.MP_SPECULAR}, P.MP_METALLIC: ("Me", F1), P.MP_EMISSIVE_COLOR: ("Em", F3)}); m.done()
    m = Mat("Bark", inst=True, world_normal=False); m.code(HELP + "float3 mm=Texture2DSample(M1,C1Sampler,U).rgb; Nw=q.un(Texture2DSample(B1,C1Sampler,U)); Ro=mm.g; Ao=mm.r*V.r; Sp=.25; return Texture2DSample(C1,C1Sampler,U).rgb*(.45+.75*V.r);", dict(U="U", V="V", C1="Tex:Bark_C", M1="Tex:Bark_M", B1="Tex:Bark_N"), STD); m.done()
    WIND = """
float2 a=P.xy*.0019; float gust=.55+.45*sin(a.x*.31+T*.37)*sin(a.y*.23-T*.29); float2 w=float2(sin(a.x+a.y*.7+T*1.25),cos(a.y*1.1-a.x*.4+T*1.02))*gust;
w+=.30*float2(sin(P.y*.027+T*3.0),sin(P.x*.024+T*2.6)); """
    LEAF = {P.MP_BASE_COLOR: ("C", F3), P.MP_NORMAL: ("Nw", F3), P.MP_ROUGHNESS: ("Ro", F1), P.MP_AMBIENT_OCCLUSION: ("Ao", F1), P.MP_SPECULAR: ("Sp", F1), P.MP_SUBSURFACE_COLOR: ("Ss", F3)}
    tones = dict(Dark=(0x123f34, 0x0f4650, 0x7a1f3c), Mid=(0x2f8f4e, 0x2a9c86, 0xe2553f), Light=(0xb9e05c, 0xa6ecb0, 0xffc56e))
    for name, cut in (("Leaf", True), ("LeafCore", False)):
        m = Mat(name, two=True, model=FOL, blend=MASK if cut else None, inst=True); par = {k: (k, hexl(v[0])) for k, v in tones.items()}
        body = """
float4 t=TEX; float s=saturate(t.g*1.25)*V.r+.10*(R-.5); float3 c=lerp(Dark.rgb,Mid.rgb,smoothstep(.12,.50,s)); c=lerp(c,Light.rgb,smoothstep(.46,.98,s)); c*=lerp(float3(.90,.98,1.05),float3(1.12,1.03,.86),V.b); c=lerp(c,c*float3(1.18,.98,.80),R);
Ro=.72; Sp=.22; Ao=.45+.55*V.r; Ss=c*float3(1.05,1.0,.55)*(.30+.55*V.r); Nw=NRM; """ + ("Om=t.a;" if cut else "") + " return c;"
        inp = dict(V="V", N="N", R="R", **par)
        if cut: inp.update(U="U", C1="Tex:Leaves_C", B1="Tex:Leaves_N"); body = HELP + body.replace("TEX", "Texture2DSampleBias(C1,C1Sampler,U,-.6)").replace("NRM", "normalize(N+.55*(q.un(Texture2DSample(B1,C1Sampler,U)).xyx*float3(1,1,.3)))")
        else: body = body.replace("TEX", "float4(.42,.42,.42,1)").replace("NRM", "N")
        m.code(body, inp, {**LEAF, **({P.MP_OPACITY_MASK: ("Om", F1)} if cut else {})}); m.code(WIND + "return float3(w*13*V.g, 3.5*sin(P.x*.013+T*1.9)*V.g);", dict(P="P", T="T", V="V"), {P.MP_WORLD_POSITION_OFFSET: ("W", F3)}); m.done()
        if cut: m.m.set_editor_property("opacity_mask_clip_value", .38); lib.save_loaded_asset(m.m, False)
        for i, tag in enumerate("ABC"):
            p = f"{D}/{name}{tag}"; mi = lib.load_asset(p) if lib.does_asset_exist(p) else tools.create_asset(name + tag, D, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()); edit.set_material_instance_parent(mi, m.m); [edit.set_material_instance_vector_parameter_value(mi, k, hexl(v[i])) for k, v in tones.items()]; edit.update_material_instance(mi); lib.save_loaded_asset(mi, False)
    SINK = "float3 o=float3(w*S*V.g,0); o.z-=(1-F)*75; return o;"
    m = Mat("Blade", two=True, model=FOL, inst=True)
    m.code(MEADOW + """float3 c=lerp(float3(.020,.085,.030),float3(.30,.56,.075),smoothstep(.30,1.02,V.r)); c=lerp(c,float3(.62,.66,.20),pow(V.g,3)*.55*(.4+R)); c*=tone*lerp(.82,1.18,R); Nw=normalize(lerp(N,float3(0,0,1),.55)); Ro=.62; Sp=.30; Ao=.35+.65*V.r; Ss=c*float3(1.0,1.05,.45)*.75*V.r; return c;""", dict(P="P", N="N", V="V", R="R", Z="Tex:Noise_M"), LEAF); m.code(WIND + SINK.replace("S*", "15*"), dict(P="P", T="T", V="V", F="F"), {P.MP_WORLD_POSITION_OFFSET: ("W", F3)}); m.done()
    m = Mat("Petal", two=True, model=FOL, inst=True)
    m.code("float3 c=lerp(One.rgb,Two.rgb,smoothstep(.35,.65,frac(V.b*.6+R*1.7))); c*=.55+.55*V.r; Nw=N; Ro=.6; Sp=.25; Ao=1; Ss=c*.7; return c;", dict(N="N", V="V", R="R", One=("One", hexl(0xfff3e2)), Two=("Two", hexl(0xff9ec0))), LEAF); m.code(WIND + SINK.replace("S*", "15*"), dict(P="P", T="T", V="V", F="F"), {P.MP_WORLD_POSITION_OFFSET: ("W", F3)}); m.done()
    for tag, one, two in (("Daisy", 0xfffaf0, 0xffd9e8), ("Bell", 0x8f7bff, 0x5fb4ff), ("Star", 0xff6f61, 0xffb347)):
        p = f"{D}/Petal{tag}"; mi = lib.load_asset(p) if lib.does_asset_exist(p) else tools.create_asset("Petal" + tag, D, u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew()); edit.set_material_instance_parent(mi, m.m); edit.set_material_instance_vector_parameter_value(mi, "One", hexl(one)); edit.set_material_instance_vector_parameter_value(mi, "Two", hexl(two)); edit.update_material_instance(mi); lib.save_loaded_asset(mi, False)
    m = Mat("Pollen", inst=True); m.code("Nw=N; Ro=.8; Ao=1; Sp=.2; return float3(.95,.55,.06);", dict(N="N"), STD); m.done()
    # ---- Water
    m = Mat("Pond")          # vertex color R: depth 0 shore .. 1 deep
    m.code(HELP + """float2 a=P.xy/620, b=q.turn(P.xy)/270; float3 n1=q.un(Texture2DSample(B1,B1Sampler,a+T*float2(.011,.017))), n2=q.un(Texture2DSample(B1,B1Sampler,b-T*float2(.021,.009)));
float dist=saturate(D/14000); float2 n=(n1.xy+n2.xy*.7)*lerp(.34,.10,dist); Nw=normalize(float3(n,1)); float3 f=Texture2DSample(M1,B1Sampler,P.xy/520+n*.10+T*.006).rgb;
float fres=pow(1-saturate(dot(Nw,E)),4); float shore=smoothstep(.20,.02,V.r+.05*sin(T*.9+P.x*.004)); float foam=saturate(shore*(.25+f.r*1.1)+smoothstep(.55,1,f.r)*.07*(1-dist));
float3 c=lerp(float3(.20,.66,.58),float3(.008,.17,.25),smoothstep(.03,.75,V.r)); c=lerp(c,float3(.05,.36,.42),.5*f.b); Ro=lerp(.045,.55,foam); Ao=1; Sp=.7; Em=c*.10+fres*float3(.16,.08,.09)*(1-foam); return lerp(c,float3(.90,.97,1),foam);""", dict(P="P", V="V", T="T", D="D", E="E", B1="Tex:Water_N", M1="Tex:Water_M"), {**STD, P.MP_EMISSIVE_COLOR: ("Em", F3)}); m.done()
    m = Mat("Cascade", two=True, blend=MASK)          # uv: x across the sheet, y metres fallen
    m.code(HELP + """float x=U.x, y=U.y; float sp=T*1.05; float3 a=Texture2DSample(M1,M1Sampler,float2(y*.014-sp*.20,x*.30+V.b)).rgb, b=Texture2DSample(M1,M1Sampler,float2(y*.030-sp*.36,x*.85+V.b*3)).rgb, z=Texture2DSample(M1,M1Sampler,float2(y*.006-sp*.10,x*.14+V.b*5)).rgb;
float s=smoothstep(.22,.80,a.g*.50+b.g*.30+z.g*.30); float edge=smoothstep(0,.22,x)*smoothstep(1,.78,x); float fall=saturate(y/105); float froth=saturate(smoothstep(.30,.95,s)+smoothstep(.03,0,abs(y-.6)*.03)*.7+fall*.45);
float3 c=lerp(float3(.02,.20,.30),float3(.80,.92,1),froth); Nw=normalize(N+float3(a.g-.5,b.g-.5,(z.g-.5))*.8); Ro=lerp(.12,.6,froth); Ao=1; Sp=.5; Em=c*(.05+.07*froth); float dn=frac(52.98*frac(dot(floor(SvPosition.xy)+frac(T*7)*13,float2(.0671,.00584))));
Om=saturate(s*1.7+edge*.9-.55-.35*fall)*edge*2.2*(1-smoothstep(.58,1,fall))-dn*.55+.28; return c;""".replace("SvPosition", "Parameters.SvPosition"), dict(U="U", V="V", T="T", N="N", M1="Tex:Water_M"), {**STD, P.MP_EMISSIVE_COLOR: ("Em", F3), P.MP_OPACITY_MASK: ("Om", F1)}); m.done()
    # ---- Hero
    # Airflow set by the game each frame. Vertex green runs 0 at the root to 1 at the tip.
    AIR = "float g=V.g*V.g, h=V.b*23+V.r*11; float3 s=N*sign(dot(N,float3(.31,.52,.79))); return Trail.rgb*g + s*Flutter*g*(sin(Beat+h)+.45*sin(2*Beat+h*3.1));"
    airflow = lambda m: m.code(AIR, dict(N="N", V="V", Flutter=["Flutter", 0.0], Beat=["Beat", 0.0], Trail=("Trail", u.LinearColor(0, 0, 0, 0))), {P.MP_WORLD_POSITION_OFFSET: ("W", F3)})
    def cloth(name, a, b, gold, tile): 
        m = Mat(name, two=True, world_normal=False); m.code(HELP + """float4 t=Texture2DSample(C1,C1Sampler,U*TILE); float3 n=q.un(Texture2DSample(B1,C1Sampler,U*TILE)); float g=smoothstep(.35,.6,t.a)*GOLD; float3 c=lerp(Aa.rgb,Bb.rgb,saturate(V.r*1.15-.25))*(.55+.75*t.r)*(.35+.75*V.r); Nw=n; Ro=lerp(.82,.34,g); Me=g; Ao=.4+.6*V.r; Em=g*float3(.20,.10,.02)+c*.05; return lerp(c,float3(1,.66,.24),g);""".replace("TILE", tile).replace("GOLD", gold), dict(U="U", V="V", C1="Tex:Fabric_C", B1="Tex:Fabric_N", Aa=("Aa", hexl(a)), Bb=("Bb", hexl(b))), {P.MP_BASE_COLOR: ("C", F3), P.MP_NORMAL: ("Nw", F3), P.MP_ROUGHNESS: ("Ro", F1), P.MP_METALLIC: ("Me", F1), P.MP_AMBIENT_OCCLUSION: ("Ao", F1), P.MP_EMISSIVE_COLOR: ("Em", F3)}); name == "Cape" and airflow(m); m.done()
    cloth("Robe", 0x0b2e4a, 0x1f86a0, "1.0", "float2(1,1)"); cloth("Cape", 0x8e1f1c, 0xff6a35, ".9", "float2(1.0,.8)"); cloth("Lining", 0x1a1028, 0x4a2348, "0.0", "2")
    for name, c, ro, em in (("Leather", 0x3a2430, .55, 0), ("Shade", 0x0a0814, .95, 0), ("Eyes", 0xfff0b0, .4, 7)):
        m = Mat(name); m.code(f"Nw=N; Ro={ro}; Ao=1; Sp=.35; Em=Aa.rgb*{em}; return Aa.rgb;", dict(N="N", Aa=("Aa", hexl(c))), {**STD, P.MP_EMISSIVE_COLOR: ("Em", F3)}); m.done()
    m = Mat("Feather", two=True, model=FOL, blend=MASK, inst=True, world_normal=False); m.code(HELP + """float4 t=Texture2DSampleBias(C1,C1Sampler,float2(U.x,1-U.y),-.7); float3 lo=float3(.62,.055,.02), md=float3(1,.42,.055), hi=float3(1,.88,.62); float h=saturate(V.b); float3 root=lerp(md,hi,smoothstep(.35,.9,h)), tip=lerp(lo,lerp(md,hi,.55),smoothstep(.12,.75,h)); float3 c=lerp(root,tip,smoothstep(.18,.92,V.g)); c=lerp(c,hi,smoothstep(.93,.99,V.g)*.55); c*=(.42+.80*t.r)*(.55+.5*V.r);
Nw=q.un(Texture2DSample(B1,C1Sampler,float2(U.x,1-U.y))); Ro=.5; Sp=.4; Ao=.6+.4*V.r; Ss=c*.75; Em=c*.05; Om=t.a; return c;""", dict(U="U", V="V", C1="Tex:Feather_C", B1="Tex:Feather_N"), {**LEAF, P.MP_EMISSIVE_COLOR: ("Em", F3), P.MP_OPACITY_MASK: ("Om", F1)}); airflow(m); m.done()
    # ---- Light
    GLOW = {**STD, P.MP_EMISSIVE_COLOR: ("Em", F3)}
    m = Mat("Crystal", inst=True); m.code("float f=pow(1-saturate(abs(dot(N,E))),2.2); float vein=pow(abs(sin(P.z*.045+P.x*.021+3*sin(P.y*.017+R*9))),14); Nw=N; Ro=.10; Ao=1; Sp=.9; Em=lerp(float3(.008,.10,.24),float3(.03,.42,.62),V.r)*(.35+1.1*f)+vein*float3(.15,.6,.8)*.45+.12*sin(T*1.1+R*20)*float3(.05,.3,.36); return lerp(float3(.01,.12,.24),float3(.18,.70,.82),V.r);", dict(P="P", N="N", E="E", V="V", T="T", R="R"), GLOW); m.done()
    m = Mat("Ember"); m.code("float f=pow(1-saturate(abs(dot(N,E))),1.8); Nw=N; Ro=.12; Ao=1; Sp=.8; Em=lerp(float3(.55,.09,.005),float3(1.75,.62,.07),V.r)*(.9+.12*sin(T*2.3))+f*float3(1.8,.75,.12); return float3(1,.55,.12);", dict(N="N", E="E", V="V", T="T"), GLOW); m.done()
    m = Mat("Gem"); m.code("float f=pow(1-saturate(abs(dot(N,E))),2); Nw=N; Ro=.08; Ao=1; Sp=.9; Em=float3(.02,.65,.62)*(.5+f*2); return float3(.02,.55,.55);", dict(N="N", E="E"), GLOW); m.done()
    m = Mat("Gust", two=True, model=u.MaterialShadingModel.MSM_UNLIT, blend=u.BlendMode.BLEND_ADDITIVE); m.code("float r=length(U-.5)*2; float ring=smoothstep(.55,.86,r)*smoothstep(1,.9,r); float4 z=Texture2DSample(Z,ZSampler,float2(atan2(U.y-.5,U.x-.5)*.6366,r*.4-T*.3)); return float3(1,.86,.66)*ring*(.25+z.g*1.3)*Power;", dict(U="U", T="T", Z="Tex:Noise_M", Power=["Power", 0.0]), {P.MP_EMISSIVE_COLOR: ("C", F3)}); m.done()
    # Additive light. Vertex red: strength. Green 1: a pulse that travels along V, offset by blue.
    m = Mat("Streak", two=True, model=u.MaterialShadingModel.MSM_UNLIT, blend=u.BlendMode.BLEND_ADDITIVE); m.code("float s=pow(saturate(1-abs(U.x*2-1)),1.6); float t=frac(U.y*.5+V.b+Phase); float pulse=lerp(1,smoothstep(0,.35,t)*smoothstep(.8,.45,t)*smoothstep(0,.2,U.y)*smoothstep(1,.8,U.y),V.g); return Tint.rgb*s*pulse*V.r*Power;", dict(U="U", V="V", Phase=["Phase", 0.0], Power=["Power", 1.0], Tint=("Tint", u.LinearColor(1, .90, .74, 1))), {P.MP_EMISSIVE_COLOR: ("C", F3)}); m.done()
    # Impact frame: the picture becomes two inks with contour lines and speed lines, then melts back.
    m = Mat("Impact", model=u.MaterialShadingModel.MSM_UNLIT); m.m.set_editor_property("material_domain", u.MaterialDomain.MD_POST_PROCESS); L = u.BlendableLocation; m.m.set_editor_property("blendable_location", next(getattr(L, k) for k in ("BL_SCENE_COLOR_AFTER_TONEMAPPING", "BL_AFTER_TONEMAPPING") if hasattr(L, k)))
    src = m.e(u.MaterialExpressionSceneTexture, scene_texture_id=u.SceneTextureId.PPI_POST_PROCESS_INPUT0); m.memo["S"] = src; m.memo["Q"] = m.e(u.MaterialExpressionScreenPosition)
    m.code("""
float2 b=GetDefaultSceneTextureUV(Parameters,14), px=GetSceneTextureViewSize(14).zw*1.6; float3 W=float3(.30,.59,.11);
#define LUM(o) dot(SceneTextureLookup(b+px*(o),14,false).rgb,W)
float l=dot(S.rgb,W); float2 e=float2(LUM(float2(1,0))-LUM(float2(-1,0)),LUM(float2(0,1))-LUM(float2(0,-1))); float line_=smoothstep(.10,.26,length(e));
float2 q=(Q.xy-float2(.5,.54))*float2(1.7778,1); float r=length(q), a=atan2(q.y,q.x); float k=floor(a*31.83), n=frac(sin(k*12.9898)*43758.5453), f=abs(frac(a*31.83)-.5)*2; float ray=step(.52,n)*smoothstep(.95,.35,f+(1-saturate((r-.30-.35*frac(n*7.3))*2.2)));
float3 dark=float3(.030,.018,.085), light=float3(1,.93,.77); float3 c=lerp(dark,light,smoothstep(.36,.46,l)); c=lerp(c,dark,line_); c=lerp(c,l>.41?dark:float3(1,.62,.20),ray);
return lerp(S.rgb,c,smoothstep(0,.85,Power));""", dict(S="S", Q="Q", Power=["Power", 0.0]), {P.MP_EMISSIVE_COLOR: ("C", F3)}); m.done()
    # ---- Sky dome: painted gradient, high clouds, and a sea of cloud below
    m = Mat("Heaven", two=True, model=u.MaterialShadingModel.MSM_UNLIT)
    m.code("""
float jit=frac(52.9829189*frac(dot(floor(Parameters.SvPosition.xy)+5.588238*(View.StateFrameIndexMod8),float2(.06711056,.00583715)))); float3 ray=-normalize(E); float3 sun=normalize(float3(.968,.243,.112)); float sd=saturate(dot(ray,sun)); float h=ray.z; float3 rose=lerp(float3(.78,.27,.10),float3(.50,.135,.20),saturate(h*4)); float3 zen=lerp(float3(.055,.20,.40),float3(.018,.045,.20),saturate(h*1.3));
float3 sky=lerp(rose,zen,smoothstep(.06,.50,h)); sky+=pow(sd,9)*float3(.36,.13,.03)+pow(sd,90)*float3(1.1,.52,.16);
if(h>.0) sky+=smoothstep(.99925,.99955,dot(ray,sun))*float3(9,5.6,2.4)*smoothstep(0,.02,h);
if(h>.045){ float3 light=0; float vis=1; float amount=smoothstep(.045,.26,h); [loop] for(int i=0;i<12;i++){ float t=(i+jit)/12.; float3 p=(K+(33000+16500*t-K.z)/h*ray)*.000088; p.x+=T*.018; p.z*=1.7; float3 w=p+.43*sin(p.yzx*1.55); float wave=sin(w.x)+cos(w.y*1.24)+.5*sin(w.z+w.y-w.x)+dot(sin(w*3.3+cos(p.yzx*4.5)),float3(.26,.24,.19))+.13*dot(cos(p*8.1),sin(p.yzx*10.1)); wave+=(Texture2DSampleLevel(Z,ZSampler,p.xy*.21,1).g-.5)*1.1; float den=saturate(wave-.42-5.3*(t-.5)*(t-.5)); float op=1-exp(-den*.42*amount/h); float3 tint=lerp(float3(.13,.085,.22),float3(.88,.47,.33),saturate(t+.10-.34*den)); tint+=pow(sd,5)*float3(.70,.28,.07); light+=tint*vis*op; vis*=1-op; } sky=light+vis*sky; }
float3 haze=lerp(float3(.52,.19,.17),float3(.92,.36,.12),pow(sd,3));
if(h<.02){ float dn=max(-h,.0015); float near=(K.z+8600)/dn; float3 col=haze; float vis=1; float3 acc=0; float dz=6200./dn/20.; dz=min(dz,2600+near*.05); float lod=clamp(log2(near/9000),0,6);
 [loop] for(int i=0;i<20;i++){ float dist=near+dz*(i+jit); float3 p=K+ray*dist; float2 a=p.xy+float2(T*140,T*60); float b0=Texture2DSampleLevel(Z,ZSampler,a/118000,max(0,lod-1)).r, b1=1-abs(2*Texture2DSampleLevel(Z,ZSampler,a/43000+.31,lod).r-1), b2=1-abs(2*Texture2DSampleLevel(Z,ZSampler,a/15500,lod).g-1); float ht=b0*.46+b1*.36+b2*.18; float top=-14800+6900*smoothstep(.22,.86,ht); float den=saturate((top-p.z)/900); if(den>0){ float s1=1-abs(2*Texture2DSampleLevel(Z,ZSampler,(a+sun.xy*2600)/43000+.31,lod).r-1), s2=1-abs(2*Texture2DSampleLevel(Z,ZSampler,(a+sun.xy*1100)/15500,lod).g-1); float lit=saturate(.56+(b1-s1)*2.0+(b2-s2)*.9+(ht-.52)*1.5); float3 cc=lerp(float3(.105,.070,.21),float3(.80,.40,.30),lit*lit); cc+=pow(sd,3)*float3(.42,.16,.03)*lit; float far=1-exp(-dist/150000); cc=lerp(cc,haze,far); float op=1-exp(-den*2.2); acc+=vis*op*cc; vis*=1-op; if(vis<.02) break; } }
 col=acc+vis*lerp(float3(.12,.08,.23),haze,1-exp(-near/110000)); sky=lerp(sky,col,smoothstep(.02,-.012,h)); }
return sky*Level;""", dict(E="E", K="K", T="T", Z="Tex:Noise_M", Level=["Level", 1.0]), {P.MP_EMISSIVE_COLOR: ("C", F3)}); m.done()

KITS=os.environ.get("SKY_KIT","").split()
if "kit" in do:
    swap = dict(Daisy="PetalDaisy", Bell="PetalBell", Star="PetalStar")
    for f in sorted((ART / "Kit").glob("*.fbx")):
        if KITS and f.stem not in KITS: continue
        o = bring(f, D + "/Kit"); sm = next(a for a in o if isinstance(a, u.StaticMesh)); ns = sm.get_editor_property("nanite_settings"); ns.enabled = f.stem in ("Arch", "Column", "RockA", "RockB", "CrystalA", "CrystalB"); sm.set_editor_property("nanite_settings", ns)
        for i, x in enumerate(sm.static_materials):
            n = str(x.material_slot_name); n = swap.get(f.stem, n) if n == "Petal" else n; mt = lib.load_asset(f"{D}/{n}" + ("A" if n in ("Leaf", "LeafCore") else "")); assert mt, (f.stem, n); sm.set_material(i, mt)
        sub = u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
        if sub: sub.remove_collisions(sm)
        lib.save_loaded_asset(sm, False); b = sm.get_bounding_box(); u.log(f"SKY_LOOK kit {f.stem} slots={[str(x.material_slot_name) for x in sm.static_materials]} size={[round(v) for v in (b.max - b.min).to_tuple()]}")
u.log("SKY_LOOK done")
