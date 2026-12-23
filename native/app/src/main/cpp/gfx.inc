// ---- rendering engine: shaders, meshes, procedural pixel textures, particles, low-res FBO
struct Vert { float x, y, z, nx, ny, nz, u, v; uint8_t r, g, b, a; };
struct Mesh {
  GLuint vbo = 0; int n = 0; V3 c; float r = 0;
  void release() { if (vbo) glDeleteBuffers(1, &vbo); vbo = 0; n = 0; }
};
static bool glReady = false;
static std::vector<GLuint> deadBufs;

static GLuint compile(GLenum type, const char* src) {
  GLuint s = glCreateShader(type); glShaderSource(s, 1, &src, nullptr); glCompileShader(s);
  GLint ok = 0; glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
  if (!ok) { char log[512]; glGetShaderInfoLog(s, 512, nullptr, log); std::fprintf(stderr, "shader error: %s\n", log); }
  return s;
}
static GLuint makeProg(const char* vs, const char* fs) {
  GLuint p = glCreateProgram(); glAttachShader(p, compile(GL_VERTEX_SHADER, vs)); glAttachShader(p, compile(GL_FRAGMENT_SHADER, fs));
  glLinkProgram(p); return p;
}

// ---------- world shader: per-fragment hemisphere + sun + 2 point lights + exp2 fog
static const char* WVS =
  "attribute vec3 a_pos;attribute vec3 a_nrm;attribute vec2 a_uv;attribute vec4 a_col;\n"
  "uniform mat4 u_vp;uniform mat4 u_model;uniform vec3 u_vx;uniform mat4 u_shVP;\n"   // u_vx: x = time, y = water level (below -9000: not drawing water)
  "varying vec3 v_nrm;varying vec3 v_pos;varying vec2 v_uv;varying vec4 v_col;varying float v_wd;varying vec4 v_sh;\n"
  "void main(){vec4 w=u_model*vec4(a_pos,1.0);v_wd=0.0;\n"
  " if(a_col.a<.75){float sw=a_uv.x*a_uv.x;float ph=a_uv.y*6.2832;w.x+=sin(u_vx.x*1.6+ph+w.z*.04)*sw*.9;w.z+=cos(u_vx.x*1.25+ph*1.3+w.x*.04)*sw*.9;}\n"   // vertex alpha < .75 marks foliage: wind sway weighted by uv.x
  " else if(u_vx.y>-9000.0){v_wd=u_vx.y-a_pos.y;w.y=u_vx.y;}\n"    // water pass: terrain grid flattened to the water level, depth below it kept for shore shading
  " v_pos=w.xyz;v_nrm=mat3(u_model)*a_nrm;v_uv=a_uv;v_col=a_col;gl_Position=u_vp*w;\n"
  " v_sh=u_shVP*vec4(w.xyz+normalize(v_nrm)*.9,1.0);}\n";
static const char* WFS =
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
  "uniform sampler2D u_tex;uniform float u_useTex;uniform float u_useVC;uniform vec3 u_tint;uniform vec3 u_emis;uniform float u_alpha;uniform float u_unlit;\n"
  "uniform vec3 u_hemiS;uniform vec3 u_hemiG;uniform vec3 u_sunC;uniform vec3 u_sunD;\n"
  "uniform vec4 u_pl0;uniform vec3 u_plc0;uniform vec4 u_pl1;uniform vec3 u_plc1;\n"
  "uniform vec3 u_fogC;uniform float u_fogD;uniform vec3 u_cam;uniform vec3 u_camF;uniform float u_sat;uniform float u_time;uniform float u_macro;uniform float u_blend;\n"
  "uniform sampler2D u_sh;uniform vec4 u_shi;varying vec4 v_sh;uniform sampler2D u_det;\n"     // u_shi: x = shadow map size, z = 1 when shadows are on
  "varying vec3 v_nrm;varying vec3 v_pos;varying vec2 v_uv;varying vec4 v_col;varying float v_wd;\n"
  "float upk(vec4 c){return dot(c,vec4(1.0,1.0/255.0,1.0/65025.0,1.0/16581375.0));}\n"
  "float shd(vec3 sc){float N=u_shi.x;vec2 p=sc.xy*N-.5;vec2 f=fract(p);vec2 b=(floor(p)+.5)/N;float t=1.0/N;float z=sc.z-.0005;\n"                // 4-tap bilinear PCF
  " float a=step(z,upk(texture2D(u_sh,b))),c=step(z,upk(texture2D(u_sh,b+vec2(t,0.0)))),d=step(z,upk(texture2D(u_sh,b+vec2(0.0,t)))),e=step(z,upk(texture2D(u_sh,b+vec2(t,t))));\n"
  " return mix(mix(a,c,f.x),mix(d,e,f.x),f.y);}\n"
  "float hsh(vec2 p){return fract(sin(dot(p,vec2(127.1,311.7)))*43758.5453);}\n"
  "float vn(vec2 p){vec2 i=floor(p),f=fract(p);f=f*f*(3.0-2.0*f);return mix(mix(hsh(i),hsh(i+vec2(1.0,0.0)),f.x),mix(hsh(i+vec2(0.0,1.0)),hsh(i+vec2(1.0,1.0)),f.x),f.y);}\n"
  "void main(){\n"
  " vec3 vd=normalize(v_pos-u_cam);\n"
  " vec3 alb=u_tint;if(u_useTex>.5)alb*=texture2D(u_tex,v_uv).rgb;if(u_useVC>.5)alb*=v_col.rgb;\n"
  " float gnd=step(.5,u_macro)*step(u_macro,1.5);float wat=step(1.5,u_macro)*step(u_macro,2.5);float met=step(2.5,u_macro);\n"   // macro: 1 ground, 2 water, 3 painted metal (aircraft, tanks)
  " float fol=1.0-step(.75,v_col.a);float alp=u_alpha;float fm=0.0;float lava=step(.3,u_emis.r)*wat;float dd=max(v_wd,0.0);\n"
  " if(wat>.5){if(v_wd<0.0)discard;\n"                                                                                     // shore: the water grid only exists where the terrain dips under the surface
  "  float dq=smoothstep(0.0,24.0,dd);dq=floor(dq*3.0+.35)/3.0*.85+dq*.15;alb=mix(alb*1.6+vec3(.03,.09,.08),alb*.5,dq);alp=mix(.2,u_alpha,smoothstep(0.0,17.0,dd));\n"       // clear shallows, deep colour further out
  "  float s1=vn(v_pos.xz*.33+vec2(u_time*.3,-u_time*.18)),s2=vn(v_pos.xz*1.15-vec2(u_time*.5,u_time*.3));\n"
  "  fm=smoothstep(2.8,0.0,dd+(s1-.5)*2.4+sin(u_time*1.2+v_pos.x*.15+v_pos.z*.11)*.4)*smoothstep(.22,.62,s2*.65+s1*.55);alp=max(alp,fm);}\n"   // animated foam line
  " vec3 gn=vec3(0.0);float cdf=1.0-smoothstep(120.0,420.0,length(v_pos-u_cam));\n"
  " if(gnd>.5){float q=vn(v_pos.xz*.021)*.55+vn(v_pos.xz*.083)*.3+vn(v_pos.xz*.37)*.15;float qs=q*4.0;q=mix(q,(floor(qs)+smoothstep(.35,.65,fract(qs)))*.25,.75);alb*=.8+.42*q;\n"   // ground: big painted patches in a few flat tones (soft-edged steps, like gouache daubs)
  "  vec2 gp=v_pos.xz;float fl=smoothstep(.62,.93,normalize(v_nrm).y);\n"
  "  vec4 dA=texture2D(u_det,gp*.11),dB=texture2D(u_det,gp*.031+vec2(.37,.11));float gr=mix(dB.r,dA.r,cdf),rk=mix(dB.g,dA.g,cdf);\n"   // painted detail: grass strokes on flats, cracked rock on slopes, pebbles up close
  "  alb*=1.0+((gr-.5)*.6*fl+(rk-.5)*.7*(1.0-fl))*(cdf*.8+.2)+(dA.b-.5)*.14*cdf;\n"
  "  {float cl=smoothstep(.6,.35,normalize(v_nrm).y);if(cl>0.0){float sv=vn(vec2((v_pos.x+v_pos.z)*.011,(v_pos.x-v_pos.z)*.009+v_pos.y*.02));float yy=v_pos.y*.058+sv*2.2;\n"   // rock strata: only on real cliffs, wavy and uneven, soft on both edges, each layer its own strength
  "   float bd=1.0-abs(fract(yy)-.5)*2.0;float st=smoothstep(.5,.92,bd)*(.35+.65*hsh(vec2(floor(yy),7.0)))*cl*(.35+.65*cdf);alb*=1.0-st*.12;}}\n"
  "  }\n"
  " vec3 col;\n"
  " if(u_unlit>.5){col=alb+u_emis;}else{\n"
  "  vec3 n=normalize(v_nrm);if(!gl_FrontFacing)n=-n;n=normalize(n+gn*.45);\n"
  "  if(fol>.5)n=normalize(n*.62+vec3(0.0,.5,0.0));\n"
  "  if(wat>.5){vec2 w=v_pos.xz;vec2 g=vec2(sin(w.x*.21+u_time*1.1)+sin(w.y*.17-u_time*.9)+sin((w.x+w.y)*.09+u_time*.6),cos(w.y*.23+u_time*1.3)+cos(w.x*.13+u_time*.7)+cos((w.x-w.y)*.11-u_time*.5));n=normalize(n+vec3(g.x,0.0,g.y)*.05);}\n"
  "  float ndl=max(dot(n,u_sunD),0.0);if(fol>.5)ndl=pow(clamp(dot(n,u_sunD)*.55+.45,0.0,1.0),1.5);\n"
  "  float sh=1.0;if(u_shi.z>.5&&ndl>.002){vec3 sc=v_sh.xyz*.5+.5;float ed=smoothstep(0.0,.08,min(min(sc.x,sc.y),min(1.0-sc.x,1.0-sc.y)));if(ed>0.0)sh=mix(1.0,shd(sc),ed);}\n"
  "  float lt=ndl*sh;float tb=smoothstep(.12,.2,lt)*.55+smoothstep(.5,.58,lt)*.45;if(met>.5)tb=smoothstep(.1,.16,lt)*.4+smoothstep(.42,.48,lt)*.32+smoothstep(.78,.84,lt)*.28;\n"   // cartoon: light comes in flat painted bands (shade, half-tone, lit)
  "  vec3 l=mix(u_hemiG,u_hemiS,step(.0,n.y)*.6+.2)*1.3*mix(vec3(.86,.86,1.12),vec3(1.0),tb)+u_sunC*tb*vec3(1.04,1.0,.9);\n"   // painter's light: shade leans cool violet, sunlit faces lean warm
  "  l+=u_hemiS*.2*max(dot(n,-u_camF),0.0);\n"                                  // soft fill from the camera side so shaded walls stay readable
  "  vec3 d0=u_pl0.xyz-v_pos;float a0=pow(clamp(1.0-length(d0)/u_pl0.w,0.0,1.0),2.0);l+=u_plc0*a0*max(dot(n,normalize(d0)),0.0);\n"
  "  vec3 d1=u_pl1.xyz-v_pos;float a1=pow(clamp(1.0-length(d1)/u_pl1.w,0.0,1.0),2.0);l+=u_plc1*a1*max(dot(n,normalize(d1)),0.0);\n"
  "  float ao=mix(1.0,mix(.55,1.0,smoothstep(0.0,26.0,v_pos.y)),1.0-abs(n.y));ao=mix(ao,1.0,fol);\n"   // fake ambient occlusion: wall bases sit in the dark
  "  col=alb*l*ao+u_emis*(1.0-fm*.75*lava);\n"
  "  if(fol>.5){float bk=pow(max(dot(vd,u_sunD),0.0),3.0)*(1.0-ndl*.55);col+=alb*u_sunC*bk*.6;}\n"
  "  vec3 hh=normalize(u_sunD-vd);float sp=smoothstep(.55,.62,pow(max(dot(n,hh),0.0),mix(26.0,110.0,wat)))*step(.001,ndl)*(1.0-fol)*(1.0-gnd)*sh;col+=u_sunC*sp*mix(.35,1.0,wat);\n"
  "  float fr=pow(1.0-max(dot(n,-vd),0.0),3.0);col+=u_hemiS*fr*.5*wat+u_sunC*smoothstep(.6,.66,1.0-max(dot(n,-vd),0.0))*.16*(1.0-gnd)*(1.0-wat)*(1.0-fol);\n"
  "  if(met>.5){col*=.56;vec3 rf=reflect(vd,n);float up=smoothstep(.0,.08,rf.y)*.7+.15;vec3 sky=mix(u_hemiG*1.1,u_hemiS*1.35+u_fogC*.2,up);float sl=smoothstep(.75,.8,pow(max(dot(rf,u_sunD),0.0),40.0));\n"
  "   float fe=.14+.86*pow(1.0-max(dot(n,-vd),0.0),4.0);vec3 env=sky+u_sunC*sl*2.2;col=mix(col,env*mix(vec3(1.0),alb*1.5,.5),fe*.3+.1)+u_sunC*(sl*.3+pow(max(dot(rf,u_sunD),0.0),120.0)*.7)*sh;}   // brushed-metal sheen: sky reflection, a broad sun glint and a tight hot spot\n"
  "  if(wat>.5){col=mix(col,u_hemiS*1.05+u_fogC*.25,fr*.55);float gl=step(.8,vn(v_pos.xz*.55+vec2(u_time*.5,u_time*.35)))*step(.7,vn(v_pos.xz*.13-vec2(u_time*.15,0.0)));col+=vec3(.8,.9,1.0)*gl*.5*(1.0-lava)*(1.0-fm);vec3 fcl=(u_hemiS*.75+u_sunC*max(dot(n,u_sunD),0.0)*.55+.2);col=mix(col,mix(fcl*.95,vec3(.16,.08,.05),lava),fm);}\n"
  " }\n"
  " if(gnd>.5){float pk=max(col.r,max(col.g,col.b));if(pk>.55)col*=(.55+(pk-.55)*.5)/pk;col=mix(vec3(dot(col,vec3(.299,.587,.114))),col,.84);}\n"   // sunlit ground keeps its colour instead of bleaching to white
  " float gy=dot(col,vec3(.299,.587,.114));col=max(mix(vec3(gy),col,u_sat*.96),0.0);\n"
  " {vec3 ov=max(col-.78,0.0);col=min(col,vec3(.78))+.22*(1.0-exp(-ov/.22));}\n"
  " float dep=dot(v_pos-u_cam,u_camF);float hy=max(.5*(v_pos.y+u_cam.y),0.0);float dn=u_fogD*(.55+.95*exp(-hy*.012));float f=1.0-exp(-dn*dn*dep*dep);if(u_macro>.5&&u_macro<1.5)f=mix(f,min(f,.72),smoothstep(500.,1500.,dep));\n"   // height fog: thick near the ground, thin up high
  " vec3 fc=u_fogC+u_sunC*pow(max(dot(vd,u_sunD),0.0),5.0)*.3;\n"                                                                                         // sun scattering in the haze
  " if(u_unlit>1.5)f=0.0;gl_FragColor=vec4(mix(col,fc,clamp(f,0.0,1.0)),u_blend>.5?alp:clamp(log2(1.0+max(dep,0.0)*.125)*.1205,0.0,.996));}\n";   // opaque draws keep their (log) distance in alpha: the post pass traces ink lines where it jumps


// ---------- shadow-map program: same vertex layout and sway as the world shader, writes depth packed into RGBA8. Its uniform locations are swapped into wU[]
// while the shadow pass runs, so the ordinary draw code works unchanged (glUniform on a missing uniform is a no-op).
static const char* SHVS =
  "attribute vec3 a_pos;attribute vec3 a_nrm;attribute vec2 a_uv;attribute vec4 a_col;uniform mat4 u_vp;uniform mat4 u_model;uniform vec3 u_vx;\n"
  "void main(){vec4 w=u_model*vec4(a_pos,1.0);\n"
  " if(a_col.a<.75){float sw=a_uv.x*a_uv.x;float ph=a_uv.y*6.2832;w.x+=sin(u_vx.x*1.6+ph+w.z*.04)*sw*.9;w.z+=cos(u_vx.x*1.25+ph*1.3+w.x*.04)*sw*.9;}\n"
  " gl_Position=u_vp*w;}\n";
static const char* SHFS =
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
  "uniform float u_alpha;uniform float u_unlit;\n"
  "void main(){if(u_alpha<.99||u_unlit>.5)discard;vec4 e=fract(min(gl_FragCoord.z,.99999)*vec4(1.0,255.0,65025.0,16581375.0));gl_FragColor=e-e.yzww*vec4(1.0/255.0,1.0/255.0,1.0/255.0,0.0);}\n";

// ---------- particle shader (CPU billboards)
static const char* PVS =
  "attribute vec3 a_pos;attribute vec2 a_uv;attribute vec4 a_col;uniform mat4 u_vp;uniform vec3 u_cam;uniform vec3 u_camF;\n"
  "varying vec2 v_uv;varying vec4 v_col;varying float v_dep;\n"
  "void main(){v_uv=a_uv;v_col=a_col;v_dep=dot(a_pos-u_cam,u_camF);gl_Position=u_vp*vec4(a_pos,1.0);}\n";
static const char* PFS =
  "precision mediump float;uniform sampler2D u_tex;uniform vec3 u_fogC;uniform float u_fogD;uniform float u_cel;varying vec2 v_uv;varying vec4 v_col;varying float v_dep;\n"
  "void main(){vec4 t=texture2D(u_tex,v_uv);if(u_cel>.5){t.a=mix(t.a,smoothstep(.3,.42,t.a),.85);t.rgb=mix(t.rgb,vec3(smoothstep(.45,.6,dot(t.rgb,vec3(.333)))*.3+.7),.6);}float a=v_col.a*t.a;if(a<.004)discard;float f=1.0-exp(-u_fogD*u_fogD*v_dep*v_dep);gl_FragColor=vec4(mix(v_col.rgb*t.rgb,u_fogC,f),a);}\n";

// ---------- sky shader (no fog, no depth)
static const char* SVS = "attribute vec3 a_pos;attribute vec2 a_uv;uniform mat4 u_vp;varying vec2 v_uv;void main(){v_uv=a_uv;gl_Position=u_vp*vec4(a_pos,1.0);}\n";
static const char* SFS = "precision mediump float;uniform sampler2D u_tex;varying vec2 v_uv;void main(){gl_FragColor=vec4(texture2D(u_tex,v_uv).rgb,1.0);}\n";

// ---------- 2D shader (pixel coordinates), also used for the final upscale blit
static const char* UVS = "attribute vec2 a_pos;attribute vec2 a_uv;attribute vec4 a_col;uniform vec2 u_scr;varying vec2 v_uv;varying vec4 v_col;\n"
  "void main(){v_uv=a_uv;v_col=a_col;gl_Position=vec4(a_pos.x/u_scr.x*2.0-1.0,1.0-a_pos.y/u_scr.y*2.0,0.0,1.0);}\n";
static const char* UFS = "precision mediump float;uniform sampler2D u_tex;uniform float u_mode;varying vec2 v_uv;varying vec4 v_col;\n"
  "void main(){vec4 t=texture2D(u_tex,v_uv);if(u_mode<.5)gl_FragColor=v_col*vec4(1.0,1.0,1.0,t.a);else if(u_mode<1.5)gl_FragColor=vec4(t.rgb,1.0);else gl_FragColor=v_col*t;}\n";   // mode 2: tinted picture with its own alpha (boss portraits)

// ---------- post-process: bloom, chromatic fringe, colour grade (split toning), sun glare, vignette
static const char* FFS =
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#else\nprecision mediump float;\n#endif\n"
  "uniform sampler2D u_tex;uniform vec2 u_texel;uniform vec3 u_shT;uniform vec3 u_hiT;uniform vec4 u_g;uniform vec4 u_sun;uniform vec3 u_sunCol;uniform vec3 u_vg;varying vec2 v_uv;varying vec4 v_col;\n"
  // bright pass: judged by a mix of peak channel and luma so saturated emissives glow but a plain blue sky does not
  "vec3 bp(vec3 s){float l=dot(s,vec3(.299,.587,.114));return s*smoothstep(u_sun.z,u_sun.z+.32,.5*(max(s.r,max(s.g,s.b))+l));}\n"
  "vec3 fx(vec2 uv){vec2 t=u_texel;const vec3 K=vec3(.299,.587,.114);vec3 rM=texture2D(u_tex,uv).rgb;float lM=dot(rM,K);\n"   // FXAA-lite: blur along detected edges only
  " float lNW=dot(texture2D(u_tex,uv+vec2(-1.0,-1.0)*t).rgb,K),lNE=dot(texture2D(u_tex,uv+vec2(1.0,-1.0)*t).rgb,K),lSW=dot(texture2D(u_tex,uv+vec2(-1.0,1.0)*t).rgb,K),lSE=dot(texture2D(u_tex,uv+vec2(1.0,1.0)*t).rgb,K);\n"
  " float lmin=min(lM,min(min(lNW,lNE),min(lSW,lSE))),lmax=max(lM,max(max(lNW,lNE),max(lSW,lSE)));\n"
  " if(lmax-lmin<max(.0312,lmax*.125))return rM;\n"
  " vec2 dir=vec2(-((lNW+lNE)-(lSW+lSE)),(lNW+lSW)-(lNE+lSE));float dr=max((lNW+lNE+lSW+lSE)*.03125,.0078);float rc=1.0/(min(abs(dir.x),abs(dir.y))+dr);dir=clamp(dir*rc,-8.0,8.0)*t;\n"
  " vec3 a=.5*(texture2D(u_tex,uv+dir*(1.0/3.0-.5)).rgb+texture2D(u_tex,uv+dir*(2.0/3.0-.5)).rgb);\n"
  " vec3 b=a*.5+.25*(texture2D(u_tex,uv+dir*-.5).rgb+texture2D(u_tex,uv+dir*.5).rgb);float lb=dot(b,K);return (lb<lmin||lb>lmax)?a:b;}\n"
  "void main(){\n"
  " vec2 uv=v_uv;vec2 ca=(uv-.5)*.0025;\n"
  " vec3 c=fx(uv);\n"
  " if(u_g.z>.001){vec2 t=u_texel*u_vg.z;\n"
  "  vec3 b=bp(texture2D(u_tex,uv+t*vec2(4.0,0.0)).rgb)+bp(texture2D(u_tex,uv-t*vec2(4.0,0.0)).rgb)+bp(texture2D(u_tex,uv+t*vec2(0.0,4.0)).rgb)+bp(texture2D(u_tex,uv-t*vec2(0.0,4.0)).rgb);\n"
  "  b+=.7*(bp(texture2D(u_tex,uv+t*vec2(10.0,10.0)).rgb)+bp(texture2D(u_tex,uv-t*vec2(10.0,10.0)).rgb)+bp(texture2D(u_tex,uv+t*vec2(10.0,-10.0)).rgb)+bp(texture2D(u_tex,uv-t*vec2(10.0,-10.0)).rgb));\n"
  "  c+=(vec3(1.0)-c)*min(b*(u_g.z*1.1/6.8),vec3(1.0));}\n"
  " c*=u_g.w;\n"
  // soft shoulder: highlights roll off towards white instead of clipping channel by channel
  " vec3 o=max(c-.7,0.0);c=min(c,vec3(.7))+.26*(1.0-exp(-o/.26));\n"
  // vibrance: lift dull colours more than already vivid ones
  " float l=dot(c,vec3(.299,.587,.114));float sa=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));\n"
  " c=clamp(mix(vec3(l),c,1.0+(u_g.y-1.0)*(1.0-sa)),0.0,1.0);\n"
  " c=mix(c,c*c*(3.0-2.0*c),u_g.x);\n"
  " {float lc=dot(c,vec3(.299,.587,.114));c=clamp(mix(vec3(lc),c,.97)+vec3(.012,.012,.016),0.0,1.0);}\n"   // cheerful: richer colour, lifted shadows, a touch of warmth
  " l=dot(c,vec3(.299,.587,.114));\n"
  " c*=mix(vec3(1.0),u_shT*1.9,.36*(1.0-smoothstep(0.0,.55,l)));\n"
  " c*=mix(vec3(1.0),u_hiT*1.55,.30*smoothstep(.35,1.0,l));\n"
  " if(u_sun.w>.001){vec3 sc=texture2D(u_tex,u_sun.xy).rgb+texture2D(u_tex,u_sun.xy+vec2(.012,0.0)).rgb+texture2D(u_tex,u_sun.xy-vec2(.012,0.0)).rgb;float vis=smoothstep(.9,2.5,sc.r+sc.g+sc.b);\n"
  "  vec2 d=(uv-u_sun.xy)*vec2(u_vg.y,1.0);float dd=length(d);\n"
  "  c+=u_sunCol*(exp(-dd*6.5)*.11+exp(-dd*30.0)*.26+exp(-abs(d.y)*70.0)*exp(-abs(d.x)*3.5)*.10)*u_sun.w*vis;}\n"
  " {vec2 t=u_texel*clamp(u_vg.z*.6,1.0,2.0);vec2 j=vec2(sin(uv.y*83.0+uv.x*19.0),cos(uv.x*71.0-uv.y*23.0))*.3;\n"   // ink: lines where the stored distance jumps (silhouettes, ridges), drawn with a slightly wobbly pen
  "  float zc=texture2D(u_tex,uv).a,zl=texture2D(u_tex,uv+t*(vec2(-1.0,0.0)+j)).a,zr=texture2D(u_tex,uv+t*(vec2(1.0,0.0)+j)).a,zu=texture2D(u_tex,uv+t*(vec2(0.0,-1.0)+j)).a,zd=texture2D(u_tex,uv+t*(vec2(0.0,1.0)+j)).a;\n"
  "  float e=max(abs(zl+zr-2.0*zc),abs(zu+zd-2.0*zc));float ink=smoothstep(.013,.03,e)*(1.0-.55*smoothstep(.86,.97,zc));\n"   // second difference: a flat or sloped surface gives ~0, both sides of an edge give a big jump (a two-pixel pen line)
  "  ink*=.86+.14*sin(uv.x*29.0+sin(uv.y*13.0)*2.0);c=mix(c,c*vec3(.34,.32,.4),ink*.62);}\n"   // pen pressure varies along the line; ink takes the colour of what it outlines
  " {vec2 pp=floor(uv/u_texel);float pn=fract(sin(dot(pp,vec2(12.9898,78.233)))*43758.5453);float fb=fract(sin(dot(floor(pp*vec2(.13,.5)),vec2(39.3,11.1)))*9631.7);c*=.975+.025*pn+.015*fb;}\n"   // paper grain
  " vec2 q=uv-.5;c*=1.0-u_vg.x*smoothstep(.22,.95,length(q*vec2(1.0,1.15))*1.4);\n"
  " gl_FragColor=vec4(min(c,vec3(1.0)),1.0);}\n";
struct PostFx { V3 shT = V3(.5f, .5f, .5f), hiT = V3(.5f, .5f, .5f); float con = .15f, vib = 1.1f, bloom = .6f, expo = 1.f, vig = .3f, thr = .7f; V3 sunCol = V3(1, .9f, .7f); float sunI = 0, sunX = .5f, sunY = .5f; };
static PostFx post; static bool fbLinear = true;

static GLuint progW = 0, progP = 0, progS = 0, progU = 0, progF = 0, progSh = 0;
// perf: cached uniform locations. glGetUniformLocation is a string lookup inside the driver, so code that runs every frame asks this table instead.
// Keys are (program, name pointer): pass string literals or other static names only. Cleared in initGfx and gfxLost.
struct ULocE { GLuint p; const char* n; GLint l; };
static ULocE uLocT[128]; static int uLocN = 0;
static GLint uLoc(GLuint p, const char* n) {
  for (int i = 0; i < uLocN; i++) if (uLocT[i].p == p && uLocT[i].n == n) return uLocT[i].l;
  GLint l = glGetUniformLocation(p, n); if (uLocN < 128) uLocT[uLocN++] = {p, n, l}; return l;
}
static GLint wU[40];
enum { U_VP, U_MODEL, U_TEX, U_USETEX, U_USEVC, U_TINT, U_EMIS, U_ALPHA, U_UNLIT, U_HEMIS, U_HEMIG, U_SUNC, U_SUND, U_PL0, U_PLC0, U_PL1, U_PLC1, U_FOGC, U_FOGD, U_CAM, U_CAMF, U_SAT, U_TIME, U_MACRO, U_VX, U_SHVP, U_SH, U_SHI, U_DET, U_BLEND, U_N };
static const char* wNames[U_N] = {"u_vp", "u_model", "u_tex", "u_useTex", "u_useVC", "u_tint", "u_emis", "u_alpha", "u_unlit", "u_hemiS", "u_hemiG", "u_sunC", "u_sunD", "u_pl0", "u_plc0", "u_pl1", "u_plc1", "u_fogC", "u_fogD", "u_cam", "u_camF", "u_sat", "u_time", "u_macro", "u_vx", "u_shVP", "u_sh", "u_shi", "u_det", "u_blend"};

// scene environment (set per map, per frame)
struct Env {
  V3 fogC, hemiS, hemiG, sunC, sunD; float fogD = .004f, sat = 1;
  V3 plc0, plc1; V3 pl0, pl1; float pr0 = 160, pr1 = 34; float pi0 = 0, pi1 = .6f;
};
static Env env;
static M4 gVP; static V3 gCam, gCamF; static float gFov = 62;

static Mesh makeMesh(const std::vector<Vert>& v) {
  Mesh m; if (v.empty()) return m;
  glGenBuffers(1, &m.vbo); glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
  glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(Vert), v.data(), GL_STATIC_DRAW);
  m.n = (int)v.size();
  V3 lo(1e9f, 1e9f, 1e9f), hi(-1e9f, -1e9f, -1e9f);
  for (auto& q : v) { lo.x = std::min(lo.x, q.x); lo.y = std::min(lo.y, q.y); lo.z = std::min(lo.z, q.z); hi.x = std::max(hi.x, q.x); hi.y = std::max(hi.y, q.y); hi.z = std::max(hi.z, q.z); }
  m.c = (lo + hi) * .5f; m.r = (hi - lo).len() * .5f;
  return m;
}

// ---------- materials
struct Mat { GLuint tex = 0; V3 tint = {1, 1, 1}; V3 emis = {0, 0, 0}; bool vc = false; float alpha = 1; bool unlit = false; bool blendAdd = false; bool blend = false; bool depthWrite = true; bool cullBack = false; bool metal = false; };

// Blending inside the scene buffer never touches its alpha channel: opaque surfaces store their distance there for the ink-outline pass,
// so glass, water, smoke and glows must leave it as they found it.
static inline void sceneBlend(bool add) { glBlendFuncSeparate(GL_SRC_ALPHA, add ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA, GL_ZERO, GL_ONE); }
static void setMat(const Mat& m) {
  glUniform1f(wU[U_USETEX], m.tex ? 1.f : 0.f);
  if (m.tex) glBindTexture(GL_TEXTURE_2D, m.tex);
  glUniform1f(wU[U_USEVC], m.vc ? 1.f : 0.f);
  glUniform3f(wU[U_TINT], m.tint.x, m.tint.y, m.tint.z);
  glUniform3f(wU[U_EMIS], m.emis.x, m.emis.y, m.emis.z);
  glUniform1f(wU[U_ALPHA], m.alpha); glUniform1f(wU[U_UNLIT], m.unlit ? 1.f : 0.f); glUniform1f(wU[U_MACRO], m.metal ? 3.f : 0.f);
  if (m.blendAdd) { glEnable(GL_BLEND); sceneBlend(true); }
  else if (m.blend) { glEnable(GL_BLEND); sceneBlend(false); }
  else glDisable(GL_BLEND);
  glUniform1f(wU[U_BLEND], (m.blend || m.blendAdd) ? 1.f : 0.f);
  glDepthMask(m.depthWrite ? GL_TRUE : GL_FALSE);
}
static int drawCalls = 0;
static void drawMesh(const Mesh& m, const M4& model) {
  if (!m.vbo || !m.n) return;
  glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
  glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)0);
  glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)12);
  glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vert), (void*)24);
  glVertexAttribPointer(3, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(Vert), (void*)32);
  glUniformMatrix4fv(wU[U_MODEL], 1, GL_FALSE, model.m);
  glDrawArrays(GL_TRIANGLES, 0, m.n); drawCalls++;
}
// frustum test of a bounding sphere (world space)
static bool sphereVisible(V3 c, float r) {
  V3 d = c - gCam; float z = d.dot(gCamF);
  if (z < -r) return false;
  return true;   // plane test refined in drawWorld using clip coordinates
}
static bool clipVisible(V3 c, float r) {
  const float* m = gVP.m;
  float x = m[0] * c.x + m[4] * c.y + m[8] * c.z + m[12], y = m[1] * c.x + m[5] * c.y + m[9] * c.z + m[13];
  float w = m[3] * c.x + m[7] * c.y + m[11] * c.z + m[15];
  float rr = r * 1.0f * std::max(std::fabs(m[0]) + std::fabs(m[4]) + std::fabs(m[8]), std::fabs(m[5]) + std::fabs(m[9]) + std::fabs(m[1]));
  if (w < -r) return false;
  float lim = w + rr * 1.7f;
  return x > -lim && x < lim && y > -lim && y < lim;
}

// ---------- procedural pixel textures
struct Canvas {
  int S; std::vector<uint8_t> px;
  explicit Canvas(int s) : S(s), px((size_t)s * s * 4, 0) {}
  void rect(int x, int y, int w, int h, uint32_t rgb, float a) {
    for (int j = y; j < y + h; j++) for (int i = x; i < x + w; i++) {
      int xx = ((i % S) + S) % S, yy = ((j % S) + S) % S; uint8_t* p = &px[((size_t)yy * S + xx) * 4];
      float c[3]; unpackRGB(rgb, c);
      for (int k = 0; k < 3; k++) p[k] = (uint8_t)(p[k] * (1 - a) + c[k] * 255 * a + .5f);
      p[3] = 255;
    }
  }
};
static GLuint makeTex(int w, int h, const uint8_t* px, bool repeat, bool mip, bool linear = false) {
  GLuint t; glGenTextures(1, &t); glBindTexture(GL_TEXTURE_2D, t);
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, px);
  if (mip) { glGenerateMipmap(GL_TEXTURE_2D); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST_MIPMAP_LINEAR); }
  else glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, linear ? GL_LINEAR : GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, repeat ? GL_REPEAT : GL_CLAMP_TO_EDGE);
  return t;
}
static void freeTex(GLuint& t) { if (t) glDeleteTextures(1, &t); t = 0; }
static inline uint32_t H(const char* s) { return parseHex(s); }

static GLuint texWall(uint32_t base, uint32_t seed, uint32_t lit, uint32_t dk) {
  Canvas c(32); Rng r(seed);
  c.rect(0, 0, 32, 32, base, 1);
  for (int i = 0; i < 90; i++) { bool a = r() < .5f; int x = (int)(r() * 32), y = (int)(r() * 32); c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .12f : .07f); }
  for (int cy = 0; cy < 4; cy++) for (int cx = 0; cx < 4; cx++) {
    int x = cx * 8, y = cy * 8; float q = r();
    c.rect(x + 1, y + 1, 6, 6, 0, .5f);
    uint32_t pane = q < .1f ? lit : q < .22f ? 0x05070a : dk;
    c.rect(x + 2, y + 2, 4, 4, pane, 1);
    if (q >= .22f && q < .5f) { c.rect(x + 2, y + 2, 1, 1, 0xc8d7e6, .55f); c.rect(x + 3, y + 3, 1, 1, 0xc8d7e6, .55f); }
    if (q >= .5f && q < .62f) c.rect(x + 2, y + 2, 4, 2, 0xd2c8aa, .5f);
    c.rect(x + 4, y + 2, 1, 4, 0, .45f);
    c.rect(x + 1, y + 7, 6, 1, 0xffffff, .18f);
    if (q > .88f) { c.rect(x, y + 5, 8, 1, 0x141416, .8f); c.rect(x, y + 7, 8, 1, 0x141416, .8f); }
  }
  for (int k = 0; k < 4; k++) c.rect(0, k * 8, 32, 1, 0, .3f);
  for (int i = 0; i < 2; i++) c.rect((int)(r() * 32), 0, 1, 32, 0x0a0806, .2f);
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texConc(uint32_t base) {
  Canvas c(32); Rng r(77); c.rect(0, 0, 32, 32, base, 1);
  for (int i = 0; i < 120; i++) { bool a = r() < .5f; int x = (int)(r() * 32), y = (int)(r() * 32); c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .16f : .09f); }
  for (int x = 4; x < 32; x += 16) for (int y = 4; y < 32; y += 16) c.rect(x, y, 2, 2, 0, .5f);
  c.rect(0, 0, 32, 1, 0, .3f); c.rect(0, 16, 32, 1, 0, .3f);
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texHazard() {
  Canvas c(32);
  for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) c.rect(x, y, 1, 1, ((x + y) >> 2) & 1 ? 0xffb21e : 0x17130c, 1);
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texBlock(int kind) {   // 0 grass 1 dirt 2 stone 3 plank 4 log 5 leaf 6 cobble
  static const uint32_t P[7][4] = {{0x5f9e3b, 0x4f8a2f, 0x70b046, 0x3f7a26}, {0x8a6240, 0x76502f, 0x9b7350, 0x684628}, {0x8c8c8c, 0x797979, 0x9d9d9d, 0x686868},
    {0xb48b52, 0x9e7842, 0xc49c62, 0x8c6a38}, {0x5c4428, 0x4a3520, 0x6c502e, 0x3b2a18}, {0x2f7d2a, 0x3a9333, 0x256b22, 0x46a83c}, {0x7f7f7f, 0x6b6b6b, 0x919191, 0x5a5a5a}};
  static const int klen[7] = {5, 4, 5, 5, 3, 4, 6};
  Canvas c(32); Rng r(klen[kind] * 91 + 7);
  for (int y = 0; y < 32; y += 2) for (int x = 0; x < 32; x += 2) c.rect(x, y, 2, 2, P[kind][(int)(r() * 4)], 1);
  c.rect(0, 0, 32, 1, 0, .28f); c.rect(0, 0, 1, 32, 0, .28f); c.rect(0, 16, 32, 1, 0, .28f); c.rect(16, 0, 1, 32, 0, .28f);
  if (kind == 3) { c.rect(0, 8, 32, 1, 0, .3f); c.rect(0, 24, 32, 1, 0, .3f); }
  return makeTex(32, 32, c.px.data(), true, true);
}
static GLuint texGround(uint32_t base, int gk) {   // gk: 0 plain,1 grass,2 sand,3 snow,4 lava,5 road
  Canvas c(64); Rng r(5);
  if (gk == 6) {   // sea: pixel water with white streaks
    static const uint32_t W[4] = {0x1a5da6, 0x1f68b4, 0x17559a, 0x1c62ad}; for (int y = 0; y < 64; y += 4) for (int x = 0; x < 64; x += 4) c.rect(x, y, 4, 4, W[(int)(r() * 4)], 1);
    for (int i = 0; i < 22; i++) c.rect(((int)(r() * 14)) * 4, ((int)(r() * 16)) * 4, 8 + ((int)(r() * 2)) * 4, 2, 0xcfe8ff, .26f);
  } else if (gk == 1) { static const uint32_t P[4] = {0x5d9c3a, 0x4f8a2f, 0x6fb044, 0x478326}; for (int y = 0; y < 64; y += 4) for (int x = 0; x < 64; x += 4) c.rect(x, y, 4, 4, P[(int)(r() * 4)], 1); }
  else if (gk == 5) {
    c.rect(0, 0, 64, 64, base, 1);
    for (int i = 0; i < 400; i++) { bool a = r() < .5f; int x = (int)(r() * 64), y = (int)(r() * 64); c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .25f : .05f); }
    for (int x = 0; x < 64; x += 16) { c.rect(x, 31, 8, 2, 0xebc850, .75f); c.rect(31, x, 2, 8, 0xebc850, .75f); }
  } else {
    c.rect(0, 0, 64, 64, base, 1);
    for (int i = 0; i < 500; i++) { bool a = r() < .5f; int x = (int)(r() * 64), y = (int)(r() * 64);
      if (gk == 3) c.rect(x, y, 1, 1, a ? 0x3c506e : 0xffffff, a ? .18f : .5f); else c.rect(x, y, 1, 1, a ? 0 : 0xffffff, a ? .2f : .06f); }
    if (gk == 2) for (int y = 6; y < 64; y += 14) for (int x = 0; x < 64; x++) if (((x + y) % 9) < 4) c.rect(x, y + ((x >> 3) & 1), 1, 1, 0x78501e, .25f);
    if (gk == 4) for (int i = 0; i < 4; i++) { int x = (int)(r() * 64), y = (int)(r() * 64); for (int k = 0; k < 12; k++) { c.rect(x & 63, y & 63, 1, 1, 0xff6e14, .9f); x += (int)(r() * 3) - 1; y += (int)(r() * 3) - 1 + (k & 1); } }
    else if (gk != 3) for (int i = 0; i < 4; i++) { int x = (int)(r() * 64), y = (int)(r() * 64); for (int k = 0; k < 14; k++) { c.rect(x & 63, y & 63, 1, 1, 0, .5f); x += (int)(r() * 3) - 1; y += (int)(r() * 3) - 1 + (k & 1); } }
    for (int i = 0; i < 3; i++) { int x = (int)(r() * 64), y = (int)(r() * 64), w = 5 + (int)(r() * 8); c.rect(x, y, w, 4, 0, .18f); }
  }
  return makeTex(64, 64, c.px.data(), true, true);
}
static GLuint texSoft() {
  uint8_t px[8 * 8 * 4]; for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { bool on = std::hypot(x - 3.5f, y - 3.5f) < 3.7f; uint8_t* p = px + (y * 8 + x) * 4; p[0] = p[1] = p[2] = 255; p[3] = on ? 255 : 0; }
  return makeTex(8, 8, px, false, false);
}
// soft turbulent puffs: a 2x2 atlas of 64 px cells (four different clouds). Smoke carries its own shading (dense core darker, thin rim lighter); fire stays white so the particle colour decides.
static float pfHash(int x, int y, int s) { uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 0xffffffu) / 16777216.f; }
static float pfNoise(float x, float y, int s) {
  int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  float a = pfHash(xi, yi, s), b = pfHash(xi + 1, yi, s), c = pfHash(xi, yi + 1, s), d = pfHash(xi + 1, yi + 1, s); return (a + (b - a) * fx) * (1 - fy) + (c + (d - c) * fx) * fy;
}
static float pfSmooth(float a, float b, float x) { float t = std::min(1.f, std::max(0.f, (x - a) / (b - a))); return t * t * (3 - 2 * t); }
static GLuint texPuff(bool smoke) {
  const int C = 64, W = 128; static uint8_t px[W * W * 4];
  for (int v = 0; v < 4; v++) for (int y = 0; y < C; y++) for (int x = 0; x < C; x++) {
    float u = (x + .5f) / C * 2 - 1, w = (y + .5f) / C * 2 - 1, r = std::sqrt(u * u + w * w);
    float wx = u + .35f * (pfNoise(u * 2.1f + 5 + v * 3, w * 2.1f + 1, v) - .5f), wy = w + .35f * (pfNoise(u * 2.1f + 9, w * 2.1f + 4 + v * 5, v + 7) - .5f);   // domain warp: billowy, not blotchy
    float n = 0, am = .5f, fq = 2.1f; for (int o = 0; o < 4; o++) { n += am * pfNoise((wx + 3) * fq + v * 17.3f, (wy + 3) * fq + v * 9.1f, v + o * 13); am *= .5f; fq *= 2.03f; } n /= .9375f;
    float dn = n * 1.1f + (1 - r * r) * 1.3f - .86f, al = pfSmooth(0.f, .5f, dn) * pfSmooth(1.f, .7f, r);
    float sh = smoke ? 1.f - .3f * pfSmooth(.1f, .9f, dn) + .1f * (n - .5f) : 1.f;   // self-shadowing
    uint8_t* o = &px[(((v >> 1) * C + y) * W + (v & 1) * C + x) * 4]; uint8_t g = (uint8_t)(255.f * std::min(1.f, std::max(0.f, sh))); o[0] = o[1] = o[2] = g; o[3] = (uint8_t)(255.f * al);
  }
  return makeTex(W, W, px, false, false, true);
}
static GLuint texGlow() {   // radial falloff: sparks, embers, flashes, soft halos
  static uint8_t px[64 * 64 * 4]; for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) { float r = std::hypot((x + .5f) / 32.f - 1, (y + .5f) / 32.f - 1), a = std::pow(std::max(0.f, 1 - r), 2.f); uint8_t* o = &px[(y * 64 + x) * 4]; o[0] = o[1] = o[2] = 255; o[3] = (uint8_t)(255.f * a); }
  return makeTex(64, 64, px, false, false, true);
}
static GLuint texRingSoft() {   // shockwave: a bright thin crest with a faint trailing wake
  static uint8_t px[128 * 128 * 4]; for (int y = 0; y < 128; y++) for (int x = 0; x < 128; x++) { float r = std::hypot((x + .5f) / 64.f - 1, (y + .5f) / 64.f - 1), cr = (r - .8f) / .07f, a = std::exp(-cr * cr) + .22f * pfSmooth(.35f, .8f, r) * (1 - pfSmooth(.8f, .86f, r));
    a *= pfSmooth(1.f, .9f, r); uint8_t* o = &px[(y * 128 + x) * 4]; o[0] = o[1] = o[2] = 255; o[3] = (uint8_t)(255.f * std::min(1.f, a)); }
  return makeTex(128, 128, px, false, false, true);
}
// tileable ground detail (256 px): R grass strokes, G cracked rock, B pebble speckle; grey .5 = no change
static float pnoise(float x, float y, int P, int s) {
  int xi = (int)std::floor(x), yi = (int)std::floor(y); float fx = x - xi, fy = y - yi; fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
  auto h = [&](int a, int b) { return pfHash(((a % P) + P) % P, ((b % P) + P) % P, s); };
  return (h(xi, yi) + (h(xi + 1, yi) - h(xi, yi)) * fx) * (1 - fy) + (h(xi, yi + 1) + (h(xi + 1, yi + 1) - h(xi, yi + 1)) * fx) * fy;
}
static GLuint texDetail() {
  const int W = 256; static uint8_t px[W * W * 4];
  for (int y = 0; y < W; y++) for (int x = 0; x < W; x++) {
    float u = x / (float)W, v = y / (float)W;
    float g = 0, a = .5f; int P = 8; for (int o = 0; o < 5; o++) { g += a * pnoise(u * P * 3, v * P, P * 3, 11 + o); a *= .5f; P *= 2; }   // strokes stretched one way
    float g2 = 0; a = .5f; P = 16; for (int o = 0; o < 4; o++) { g2 += a * pnoise(u * P, v * P * 3, P, 31 + o); a *= .5f; P *= 2; }   // and the other way
    float gr = .5f + (g + g2 - .94f) * .9f;
    float r = 0; a = .5f; P = 6; for (int o = 0; o < 5; o++) { r += a * pnoise(u * P, v * P, P, 51 + o); a *= .5f; P *= 2; }
    float cr = pnoise(u * 10, v * 10, 10, 71) * .7f + pnoise(u * 20, v * 20, 20, 72) * .3f, crack = 1.f - pfSmooth(0.f, .035f, std::fabs(cr - .5f));
    float rk = .5f + (r - .47f) * .9f - .32f * crack;
    float sp = pfHash(x, y, 91); float pb = sp > .965f ? .85f : sp < .03f ? .2f : .5f;
    uint8_t* o = &px[(y * W + x) * 4]; o[0] = (uint8_t)(255 * clampf(gr, 0, 1)); o[1] = (uint8_t)(255 * clampf(rk, 0, 1)); o[2] = (uint8_t)(255 * pb); o[3] = 255;
  }
  GLuint t = makeTex(W, W, px, true, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); return t;
}
static GLuint texRing() {
  static uint8_t px[32 * 32 * 4]; for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { float d = std::hypot(x - 15.5f, y - 15.5f); uint8_t* p = px + (y * 32 + x) * 4; p[0] = p[1] = p[2] = 255; p[3] = (d > 12.5f && d < 15.5f) ? 255 : 0; }
  return makeTex(32, 32, px, false, false);
}
static GLuint texWhite() { uint8_t px[4] = {255, 255, 255, 255}; return makeTex(1, 1, px, false, false); }
static GLuint texFont() {   // Poppins atlas (font.inc, base64 alpha), smooth: linear filtering + mipmaps
  static const char* T = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/"; int dv[256]; for (int i = 0; i < 256; i++) dv[i] = -1; for (int i = 0; i < 64; i++) dv[(unsigned char)T[i]] = i;
  const int W = FNT_CW * FNT_COLS, H = FNT_CH * 6; std::vector<uint8_t> a; a.reserve(W * H); int acc = 0, bits = 0;
  for (int k = 0; FNT_B64[k]; k++) for (const char* p = FNT_B64[k]; *p; p++) { int v = dv[(unsigned char)*p]; if (v < 0) continue; acc = (acc << 6) | v; bits += 6; if (bits >= 8) { bits -= 8; a.push_back((uint8_t)((acc >> bits) & 255)); } }
  a.resize(W * H, 0); std::vector<uint8_t> px((size_t)W * H * 4);
  for (int i = 0; i < W * H; i++) { px[i * 4] = px[i * 4 + 1] = px[i * 4 + 2] = 255; px[i * 4 + 3] = a[i]; }
  GLuint t = makeTex(W, H, px.data(), false, true, true); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR); return t;
}
// ---------- shared meshes
static Mesh skyMesh, groundMesh;
static GLuint tSoft, tRing, tWhite, tFont, tPuffS, tPuffF, tGlow, tRingS, tDet;
static GLuint tSky = 0;

static void pushTri(std::vector<Vert>& o, V3 a, V3 b, V3 c, uint32_t col, float u0 = 0, float v0 = 0, float u1 = 0, float v1 = 0, float u2 = 0, float v2 = 0) {
  V3 n = (b - a).cross(c - a).norm();
  uint8_t r = (col >> 16) & 255, g = (col >> 8) & 255, bb = col & 255;
  o.push_back({a.x, a.y, a.z, n.x, n.y, n.z, u0, v0, r, g, bb, 255});
  o.push_back({b.x, b.y, b.z, n.x, n.y, n.z, u1, v1, r, g, bb, 255});
  o.push_back({c.x, c.y, c.z, n.x, n.y, n.z, u2, v2, r, g, bb, 255});
}
static const float TILE = 16;
// textured box (faces tiled every TILE units like the web version)
static void emitBox(std::vector<Vert>& o, float w, float h, float d, float x, float y, float z) {
  float x0 = x - w / 2, x1 = x + w / 2, y0 = y - h / 2, y1 = y + h / 2, z0 = z - d / 2, z1 = z + d / 2;
  auto quad = [&](V3 a, V3 b, V3 c, V3 e, float su, float sv) {   // a-b horizontal edge, a-e vertical edge
    pushTri(o, a, b, c, 0xffffff, 0, 0, su, 0, su, sv); pushTri(o, a, c, e, 0xffffff, 0, 0, su, sv, 0, sv);
  };
  // v runs downward so the texture's top row sits at the top of the wall
  quad({x0, y0, z1}, {x1, y0, z1}, {x1, y1, z1}, {x0, y1, z1}, w / TILE, -h / TILE);
  quad({x1, y0, z0}, {x0, y0, z0}, {x0, y1, z0}, {x1, y1, z0}, w / TILE, -h / TILE);
  quad({x1, y0, z1}, {x1, y0, z0}, {x1, y1, z0}, {x1, y1, z1}, d / TILE, -h / TILE);
  quad({x0, y0, z0}, {x0, y0, z1}, {x0, y1, z1}, {x0, y1, z0}, d / TILE, -h / TILE);
  quad({x0, y1, z1}, {x1, y1, z1}, {x1, y1, z0}, {x0, y1, z0}, w / TILE, d / TILE);
  quad({x0, y0, z0}, {x1, y0, z0}, {x1, y0, z1}, {x0, y0, z1}, w / TILE, d / TILE);
}
// gable / hip roof used by towns (matches roofGeo of the web version)
static void emitRoof(std::vector<Vert>& o, float w, float h, float d, float x, float y, float z) {
  V3 A(-w / 2, 0, d / 2), B(w / 2, 0, d / 2), C(w / 2, h, 0), D(-w / 2, h, 0), E(w / 2, 0, -d / 2), F(-w / 2, 0, -d / 2), G(-w / 2, h, 0), Hh(w / 2, h, 0);
  V3 tr[6][3] = {{A, B, C}, {A, C, D}, {E, F, G}, {E, G, Hh}, {B, E, Hh}, {F, A, D}};
  for (auto& t : tr) {
    V3 p[3]; float uv[3][2];
    for (int k = 0; k < 3; k++) { p[k] = t[k] + V3(x, y, z); uv[k][0] = (t[k].x + t[k].z) / 8; uv[k][1] = t[k].y / 6; }
    pushTri(o, p[0], p[1], p[2], 0xffffff, uv[0][0], uv[0][1], uv[1][0], uv[1][1], uv[2][0], uv[2][1]);
  }
}
static void emitCol(std::vector<Vert>& o, V3 lo, V3 hi, uint32_t col) {   // untextured coloured box from min/max
  V3 a(lo.x, lo.y, lo.z), b(hi.x, lo.y, lo.z), c(hi.x, hi.y, lo.z), d(lo.x, hi.y, lo.z), e(lo.x, lo.y, hi.z), f(hi.x, lo.y, hi.z), g(hi.x, hi.y, hi.z), hh(lo.x, hi.y, hi.z);
  auto q = [&](V3 p0, V3 p1, V3 p2, V3 p3) { pushTri(o, p0, p1, p2, col); pushTri(o, p0, p2, p3, col); };
  q(e, f, g, hh); q(b, a, d, c); q(f, b, c, g); q(a, e, hh, d); q(hh, g, c, d); q(a, b, f, e);
}
// lathe (surface of revolution about +Y) with flat shading, optional vertex colour
static void emitLathe(std::vector<Vert>& o, const std::vector<std::pair<float, float>>& prof, int seg, uint32_t col, float yoff = 0, float sx = 1, float sy = 1) {
  for (size_t i = 0; i + 1 < prof.size(); i++) for (int s = 0; s < seg; s++) {
    float a0 = s * 2 * PI_ / seg, a1 = (s + 1) * 2 * PI_ / seg;
    auto P = [&](size_t k, float a) { return V3(std::sin(a) * prof[k].first * sx, prof[k].second * sy + yoff, std::cos(a) * prof[k].first * sx); };
    V3 p00 = P(i, a0), p01 = P(i, a1), p10 = P(i + 1, a0), p11 = P(i + 1, a1);
    pushTri(o, p00, p10, p11, col); pushTri(o, p00, p11, p01, col);
  }
}
static void emitCyl(std::vector<Vert>& o, float r0, float r1, float h, int seg, uint32_t col, bool caps, const M4& xf, bool open = false) {
  auto T = [&](V3 p) { return V3(xf.m[0] * p.x + xf.m[4] * p.y + xf.m[8] * p.z + xf.m[12], xf.m[1] * p.x + xf.m[5] * p.y + xf.m[9] * p.z + xf.m[13], xf.m[2] * p.x + xf.m[6] * p.y + xf.m[10] * p.z + xf.m[14]); };
  for (int s = 0; s < seg; s++) {
    float a0 = s * 2 * PI_ / seg, a1 = (s + 1) * 2 * PI_ / seg;
    V3 t0(std::sin(a0) * r1, h / 2, std::cos(a0) * r1), t1(std::sin(a1) * r1, h / 2, std::cos(a1) * r1), b0(std::sin(a0) * r0, -h / 2, std::cos(a0) * r0), b1(std::sin(a1) * r0, -h / 2, std::cos(a1) * r0);
    pushTri(o, T(b0), T(t0), T(t1), col); pushTri(o, T(b0), T(t1), T(b1), col);
    if (caps && !open) { pushTri(o, T(V3(0, h / 2, 0)), T(t1), T(t0), col); pushTri(o, T(V3(0, -h / 2, 0)), T(b0), T(b1), col); }
  }
}
static void emitTorus(std::vector<Vert>& o, float R, float r, int rs, int ts) {
  for (int i = 0; i < ts; i++) for (int j = 0; j < rs; j++) {
    auto P = [&](int a, int b) { float u = a * 2 * PI_ / ts, v = b * 2 * PI_ / rs; return V3((R + r * std::cos(v)) * std::cos(u), (R + r * std::cos(v)) * std::sin(u), r * std::sin(v)); };
    V3 a = P(i, j), b = P(i + 1, j), c = P(i + 1, j + 1), d = P(i, j + 1); pushTri(o, a, b, c, 0xffffff); pushTri(o, a, c, d, 0xffffff);
  }
}

// ---------- particles (CPU billboards in a dynamic VBO)
struct PVert { float x, y, z, u, v; uint8_t r, g, b, a; };
struct Particle { V3 pos, vel; float life = 0, max = 1, s0 = 1, s1 = 1, g = 0, drag = 0, a = 1, rot = 0, spin = 0, stretch = 0, pw = 1; int var = 0; bool ease = false, flat = false; V3 c0, c1; };
struct PEmit { float life = 1, s0 = 1, s1 = 1, g = 0, drag = 0, a = 1, spin = 0, stretch = 0, pw = 1; bool ease = false, flat = false; uint32_t c0 = 0xffffff, c1 = 0xffffff; };
// spin: max rotation speed (rad/s, random sign); stretch: seconds of motion the quad is stretched along its velocity (sparks); ease: grows fast first, then settles (blasts);
// pw: alpha fade exponent (>1 holds bright, then drops); flat: lies on the ground (dust rings)
static V3 pCam;   // camera position for the stretched quads, set before the particle pass
struct Pool {
  std::vector<Particle> p; int cap = 0; bool add = true, atlas = false; GLuint tex = 0; GLuint vbo = 0; std::vector<PVert> buf;
  void init(int n, bool additive, bool atl = false) { cap = n; add = additive; atlas = atl; p.clear(); p.reserve(n); }
  void emit(V3 pos, float vx, float vy, float vz, const PEmit& o) {
    if ((int)p.size() >= cap) return;
    Particle q; q.pos = pos; q.vel = {vx, vy, vz}; q.life = q.max = o.life; q.s0 = o.s0; q.s1 = o.s1; q.g = o.g; q.drag = o.drag; q.a = o.a; q.c0 = rgbV(o.c0); q.c1 = rgbV(o.c1);
    q.rot = frand() * 6.2831853f; q.spin = (frand() - .5f) * 2.f * o.spin; q.stretch = o.stretch; q.pw = o.pw; q.ease = o.ease; q.flat = o.flat; q.var = (int)(frand() * 4.f) & 3; p.push_back(q);
  }
  void update(float dt) {
    size_t w = 0;
    for (size_t i = 0; i < p.size(); i++) {
      Particle& q = p[i]; q.life -= dt; if (q.life <= 0) continue;
      q.vel.y += q.g * dt; q.vel = q.vel * std::max(0.f, 1 - q.drag * dt); q.pos += q.vel * dt; q.rot += q.spin * dt;
      p[w++] = q;
    }
    p.resize(w);
  }
  void draw(V3 right, V3 up) {
    if (p.empty()) return;
    buf.clear(); const float ins = 1.f / 128.f;
    for (auto& q : p) {
      float t = 1 - q.life / q.max, te = q.ease ? 1 - (1 - t) * (1 - t) : t, s = lerpf(q.s0, q.s1, te) * .5f, a = q.a * (t < .08f ? t / .08f : 1) * (q.pw == 1.f ? 1 - t : std::pow(1 - t, q.pw));
      a *= clampf((q.pos.dist(pCam) - s) / (s * 2.5f), 0.f, 1.f);   // big puffs melt away near the camera instead of blocking the view
      V3 c = q.c0 * (1 - t) + q.c1 * t;
      uint8_t R = (uint8_t)(clampf(c.x, 0, 1) * 255), G = (uint8_t)(clampf(c.y, 0, 1) * 255), B = (uint8_t)(clampf(c.z, 0, 1) * 255), A = (uint8_t)(clampf(a, 0, 1) * 255);
      V3 ax, ay;
      if (q.stretch > 0) { float sp = q.vel.len(); V3 dn = sp > .01f ? q.vel * (1.f / sp) : up, sd = dn.cross(pCam - q.pos); float sl = sd.len(); if (sl < 1e-4f) continue; ax = sd * (s / sl); ay = dn * (s + sp * q.stretch * .5f); }
      else if (q.flat) { float cs = std::cos(q.rot), sn = std::sin(q.rot); ax = V3(cs, 0, sn) * s; ay = V3(-sn, 0, cs) * s; }
      else { float cs = std::cos(q.rot), sn = std::sin(q.rot); ax = (right * cs + up * sn) * s; ay = (up * cs - right * sn) * s; }
      float u0 = 0, v0 = 0, u1 = 1, v1 = 1; if (atlas) { u0 = (q.var & 1) * .5f + ins; v0 = (q.var >> 1) * .5f + ins; u1 = u0 + .5f - 2 * ins; v1 = v0 + .5f - 2 * ins; }
      V3 a0 = q.pos - ax - ay, a1 = q.pos + ax - ay, a2 = q.pos + ax + ay, a3 = q.pos - ax + ay;
      buf.push_back({a0.x, a0.y, a0.z, u0, v1, R, G, B, A}); buf.push_back({a1.x, a1.y, a1.z, u1, v1, R, G, B, A}); buf.push_back({a2.x, a2.y, a2.z, u1, v0, R, G, B, A});
      buf.push_back({a0.x, a0.y, a0.z, u0, v1, R, G, B, A}); buf.push_back({a2.x, a2.y, a2.z, u1, v0, R, G, B, A}); buf.push_back({a3.x, a3.y, a3.z, u0, v0, R, G, B, A});
    }
    if (buf.empty()) return;
    if (!vbo) glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo); glBufferData(GL_ARRAY_BUFFER, buf.size() * sizeof(PVert), buf.data(), GL_STREAM_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(PVert), (void*)12);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(PVert), (void*)20);
    glBindTexture(GL_TEXTURE_2D, tex);
    sceneBlend(add); glUniform1f(uLoc(progP, "u_cel"), atlas ? 1.f : 0.f);
    glDrawArrays(GL_TRIANGLES, 0, (int)buf.size()); drawCalls++;
  }
  void lost() { vbo = 0; tex = 0; }
};
static Pool pFire, pSmoke, pRing, pGlow;

// ---------- low-res framebuffer
static GLuint fbo = 0, fbTex = 0, fbDepth = 0; static int fbW = 0, fbH = 0;
static int SW = 800, SH = 400;
static void setupFbo(int w, int h) {
  if (fbo && w == fbW && h == fbH) return;
  if (fbo) { glDeleteFramebuffers(1, &fbo); glDeleteTextures(1, &fbTex); glDeleteRenderbuffers(1, &fbDepth); }
  fbW = w; fbH = h;
  glGenTextures(1, &fbTex); glBindTexture(GL_TEXTURE_2D, fbTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenRenderbuffers(1, &fbDepth); glBindRenderbuffer(GL_RENDERBUFFER, fbDepth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, w, h);
  glGenFramebuffers(1, &fbo); glBindFramebuffer(GL_FRAMEBUFFER, fbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, fbTex, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, fbDepth);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---------- sun shadow map: RGBA8 colour target holding packed depth (works on every GLES2 device, no depth-texture extension needed)
static GLuint shFbo = 0, shTex = 0, shDepth = 0; static int shN = 0;
static void setupShadowFbo(int n) {
  if (shFbo && shN == n) return;
  if (shFbo) { glDeleteFramebuffers(1, &shFbo); glDeleteTextures(1, &shTex); glDeleteRenderbuffers(1, &shDepth); }
  shN = n;
  glGenTextures(1, &shTex); glBindTexture(GL_TEXTURE_2D, shTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, n, n, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenRenderbuffers(1, &shDepth); glBindRenderbuffer(GL_RENDERBUFFER, shDepth); glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, n, n);
  glGenFramebuffers(1, &shFbo); glBindFramebuffer(GL_FRAMEBUFFER, shFbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, shTex, 0);
  glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, shDepth);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---------- perf: post target. The post pass (ink lines, bloom, FXAA, grade) runs at the scene buffer's own resolution and a plain blit scales the result
// to the screen. All post sampling is in scene-texel units, so the picture is the same; on a phone the screen has ~4x the pixels of the scene buffer,
// which makes the most expensive pass (about 20 texture reads per pixel) about four times cheaper.
static GLuint pfbo = 0, pfTex = 0; static int pfW = 0, pfH = 0; static bool postFullRes = false;   // true: old path, post straight at screen resolution (desktop comparisons)
static void setupPostFbo(int w, int h) {
  if (pfbo && w == pfW && h == pfH) return;
  if (pfbo) { glDeleteFramebuffers(1, &pfbo); glDeleteTextures(1, &pfTex); }
  pfW = w; pfH = h;
  glGenTextures(1, &pfTex); glBindTexture(GL_TEXTURE_2D, pfTex);
  glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
  glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
  glGenFramebuffers(1, &pfbo); glBindFramebuffer(GL_FRAMEBUFFER, pfbo);
  glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, pfTex, 0);
  glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

// ---------- perf: tile GPUs (Mali) write every attachment of a pass back to memory unless told it is not needed. The depth buffers of the scene and
// shadow passes are never read again, so they are discarded at the end of each pass (GL_EXT_discard_framebuffer; a no-op where the driver lacks it).
extern "C" { typedef void (*BrGlProc)(void); BrGlProc eglGetProcAddress(const char*); }
typedef void (*BrDiscardFn)(GLenum, GLsizei, const GLenum*);
static BrDiscardFn pDiscardFb = nullptr;
static void initDiscard() { const char* e = (const char*)glGetString(GL_EXTENSIONS); pDiscardFb = (e && std::strstr(e, "GL_EXT_discard_framebuffer")) ? (BrDiscardFn)eglGetProcAddress("glDiscardFramebufferEXT") : nullptr; }
static void discardDepth() { if (pDiscardFb) { const GLenum a = GL_DEPTH_ATTACHMENT; pDiscardFb(GL_FRAMEBUFFER, 1, &a); } }

// ---------- 2D drawing (pixel coordinates, origin top-left)
struct UVert { float x, y, u, v; uint8_t r, g, b, a; };
static std::vector<UVert> uvRect, uvText;
static inline uint32_t rgba(uint32_t rgb, float a) { return (rgb & 0xffffff) | ((uint32_t)(clampf(a, 0, 1) * 255) << 24); }
static void pushQ(std::vector<UVert>& o, float x0, float y0, float x1, float y1, float u0, float v0, float u1, float v1, uint32_t c) {
  uint8_t r = (c >> 16) & 255, g = (c >> 8) & 255, b = c & 255, a = (c >> 24) & 255;
  o.push_back({x0, y0, u0, v0, r, g, b, a}); o.push_back({x1, y0, u1, v0, r, g, b, a}); o.push_back({x1, y1, u1, v1, r, g, b, a});
  o.push_back({x0, y0, u0, v0, r, g, b, a}); o.push_back({x1, y1, u1, v1, r, g, b, a}); o.push_back({x0, y1, u0, v1, r, g, b, a});
}
static void fillRect(float x, float y, float w, float h, uint32_t c) { pushQ(uvRect, x, y, x + w, y + h, 0, 0, 1, 1, c); }
static void fillQuad(V3 a, V3 b, V3 c, V3 d, uint32_t col) {
  uint8_t r = (col >> 16) & 255, g = (col >> 8) & 255, bb = col & 255, al = (col >> 24) & 255;
  uvRect.push_back({a.x, a.y, 0, 0, r, g, bb, al}); uvRect.push_back({b.x, b.y, 0, 0, r, g, bb, al}); uvRect.push_back({c.x, c.y, 0, 0, r, g, bb, al});
  uvRect.push_back({a.x, a.y, 0, 0, r, g, bb, al}); uvRect.push_back({c.x, c.y, 0, 0, r, g, bb, al}); uvRect.push_back({d.x, d.y, 0, 0, r, g, bb, al});
}
static const float FNT_SCALE = 1.42f;   // Poppins capitals fill ~60% of a cell: scale so caps are about as tall as px suggests
static float textW(const char* s, float px) {   // px = text size in screen pixels (about the capital height + a little)
  float k = px * FNT_SCALE / FNT_CH, w = 0; for (; *s; s++) { int c = (unsigned char)*s; if (c < 32 || c > 126) c = 63; w += FNT_ADV[c - 32] * k; } return w;
}
// align: 0 left, 1 centre, 2 right
static void drawText(const char* s, float x, float y, float px, uint32_t col, int align = 0, bool shadow = true) {
  float w = textW(s, px); if (align == 1) x -= w / 2; else if (align == 2) x -= w;
  const float k = px * FNT_SCALE / FNT_CH, tw = (float)(FNT_CW * FNT_COLS), th = (float)(FNT_CH * 6), y0 = y - px * .24f;
  for (int pass = shadow ? 0 : 1; pass < 2; pass++) {
    float off = pass == 0 ? std::max(1.f, px * .07f) : 0.f, cx = x + off, cy = y0 + off; uint32_t c = pass == 0 ? (((uint32_t)(((col >> 24) & 255) * .55f)) << 24) : col;   // soft drop shadow
    for (const char* p = s; *p; p++) {
      int ch = (unsigned char)*p; if (ch < 32 || ch > 126) ch = 63; int i = ch - 32;
      float tx = (i % FNT_COLS) * (float)FNT_CW, ty = (i / FNT_COLS) * (float)FNT_CH;
      pushQ(uvText, cx, cy, cx + FNT_CW * k, cy + FNT_CH * k, tx / tw, ty / th, (tx + FNT_CW) / tw, (ty + FNT_CH) / th, c);
      cx += FNT_ADV[i] * k;
    }
  }
}
static GLuint uvbo = 0;
static void flushBatch(std::vector<UVert>& b, GLuint tex) {
  if (b.empty()) return;
  if (!uvbo) glGenBuffers(1, &uvbo);
  glBindBuffer(GL_ARRAY_BUFFER, uvbo); glBufferData(GL_ARRAY_BUFFER, b.size() * sizeof(UVert), b.data(), GL_STREAM_DRAW);
  glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(UVert), (void*)0);
  glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(UVert), (void*)8);
  glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(UVert), (void*)16);
  glBindTexture(GL_TEXTURE_2D, tex); glDrawArrays(GL_TRIANGLES, 0, (int)b.size()); b.clear();
}
// UI layers: rects and text are drawn in separate passes; ui code calls uiLayer() to push the current rects+text.
static void uiLayer() {
  glUseProgram(progU);
  GLint su = uLoc(progU, "u_scr"), sm = uLoc(progU, "u_mode"), st = uLoc(progU, "u_tex");
  glUniform2f(su, (float)SW, (float)SH); glUniform1i(st, 0); glActiveTexture(GL_TEXTURE0);
  glDisable(GL_DEPTH_TEST); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
  glUniform1f(sm, 0);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  flushBatch(uvRect, tWhite); flushBatch(uvText, tFont);
}
// a picture (RGBA texture, e.g. bossPortrait) on the UI, tinted by col: pushes what is batched so far first, so it lands above it and under what comes after
static void drawTexRect(GLuint tex, float x, float y, float w, float h, uint32_t col = 0xffffffff) {
  if (!tex) return; uiLayer(); GLint sm = uLoc(progU, "u_mode"); glUniform1f(sm, 2.f);
  static std::vector<UVert> q; q.clear(); pushQ(q, x, y, x + w, y + h, 0, 0, 1, 1, col); flushBatch(q, tex); glUniform1f(sm, 0.f);
}
static void blitFbo() {
  const bool lowPost = !postFullRes && (long)fbW * fbH * 3 < (long)SW * SH * 2;   // perf: scene buffer clearly smaller than the screen -> post at its resolution, then upscale
  const int PW = lowPost ? fbW : SW, PH = lowPost ? fbH : SH;
  if (lowPost) { setupPostFbo(fbW, fbH); glBindFramebuffer(GL_FRAMEBUFFER, pfbo); glViewport(0, 0, fbW, fbH); }
  glUseProgram(progF);
  glUniform2f(uLoc(progF, "u_scr"), (float)PW, (float)PH); glUniform1i(uLoc(progF, "u_tex"), 0);
  glUniform2f(uLoc(progF, "u_texel"), 1.f / std::max(1, fbW), 1.f / std::max(1, fbH));
  glUniform3f(uLoc(progF, "u_shT"), post.shT.x, post.shT.y, post.shT.z); glUniform3f(uLoc(progF, "u_hiT"), post.hiT.x, post.hiT.y, post.hiT.z);
  glUniform4f(uLoc(progF, "u_g"), post.con, post.vib, post.bloom, post.expo);
  glUniform4f(uLoc(progF, "u_sun"), post.sunX, post.sunY, post.thr, post.sunI);
  glUniform3f(uLoc(progF, "u_sunCol"), post.sunCol.x, post.sunCol.y, post.sunCol.z);
  glUniform3f(uLoc(progF, "u_vg"), post.vig, (float)SW / std::max(1, SH), std::max(.6f, fbH / 300.f));
  glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glActiveTexture(GL_TEXTURE0);
  glBindTexture(GL_TEXTURE_2D, fbTex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST);
  glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2); glDisableVertexAttribArray(3);
  static std::vector<UVert> q; q.clear(); pushQ(q, 0, 0, (float)PW, (float)PH, 0, 1, 1, 0, 0xffffffff);
  flushBatch(q, fbTex);
  if (lowPost) {   // plain upscale to the screen (same filter the scene buffer used to be stretched with)
    glBindFramebuffer(GL_FRAMEBUFFER, 0); glViewport(0, 0, SW, SH);
    glDepthMask(GL_TRUE); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);   // a cleared target never has to be loaded back into tile memory (Mali)
    glUseProgram(progU); glUniform2f(uLoc(progU, "u_scr"), (float)SW, (float)SH); glUniform1f(uLoc(progU, "u_mode"), 1.f); glUniform1i(uLoc(progU, "u_tex"), 0);
    glBindTexture(GL_TEXTURE_2D, pfTex); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, fbLinear ? GL_LINEAR : GL_NEAREST);
    q.clear(); pushQ(q, 0, 0, (float)SW, (float)SH, 0, 1, 1, 0, 0xffffffff); flushBatch(q, pfTex);
  }
}

static void initGfx() {
  progW = makeProg(WVS, WFS); progSh = makeProg(SHVS, SHFS); progP = makeProg(PVS, PFS); progS = makeProg(SVS, SFS); progU = makeProg(UVS, UFS); progF = makeProg(UVS, FFS);
  // attribute locations must be bound before linking: relink with fixed layout
  GLuint progs[5] = {progW, progP, progS, progU, progF};
  for (int i = 0; i < 5; i++) {
    GLuint p = progs[i];
    glBindAttribLocation(p, 0, "a_pos");
    if (i == 0) { glBindAttribLocation(p, 1, "a_nrm"); glBindAttribLocation(p, 2, "a_uv"); glBindAttribLocation(p, 3, "a_col"); }
    else if (i == 1) { glBindAttribLocation(p, 1, "a_uv"); glBindAttribLocation(p, 2, "a_col"); }
    else if (i == 2) { glBindAttribLocation(p, 1, "a_uv"); }
    else { glBindAttribLocation(p, 1, "a_uv"); glBindAttribLocation(p, 2, "a_col"); }
    glLinkProgram(p);
  }
  glBindAttribLocation(progSh, 0, "a_pos"); glBindAttribLocation(progSh, 1, "a_nrm"); glBindAttribLocation(progSh, 2, "a_uv"); glBindAttribLocation(progSh, 3, "a_col"); glLinkProgram(progSh);
  uLocN = 0; for (int i = 0; i < U_N; i++) wU[i] = glGetUniformLocation(progW, wNames[i]); initDiscard();
  tSoft = texSoft(); tRing = texRing(); tWhite = texWhite(); tFont = texFont(); tPuffS = texPuff(true); tPuffF = texPuff(false); tGlow = texGlow(); tRingS = texRingSoft(); tDet = texDetail();
  pFire.tex = tPuffF; pSmoke.tex = tPuffS; pRing.tex = tRingS; pGlow.tex = tGlow;
  // sky dome (UV: v by elevation, 1x18 texture)
  std::vector<Vert> sv; const int SG = 64, SR = 32; const float R = 1800;
  for (int j = 0; j < SR; j++) for (int i = 0; i < SG; i++) {
    auto P = [&](int a, int b, float& v) { float th = a * 2 * PI_ / SG, ph = b * PI_ / SR; v = (float)b / SR; return V3(R * std::sin(ph) * std::cos(th), R * std::cos(ph), R * std::sin(ph) * std::sin(th)); };
    float v0, v1; V3 a = P(i, j, v0), b = P(i + 1, j, v0), c = P(i + 1, j + 1, v1), d = P(i, j + 1, v1); float u0 = (float)i / SG, u1 = (float)(i + 1) / SG;   // u = azimuth, v = polar angle
    sv.push_back({a.x, a.y, a.z, 0, 0, 0, u0, v0, 255, 255, 255, 255}); sv.push_back({c.x, c.y, c.z, 0, 0, 0, u1, v1, 255, 255, 255, 255}); sv.push_back({b.x, b.y, b.z, 0, 0, 0, u1, v0, 255, 255, 255, 255});
    sv.push_back({a.x, a.y, a.z, 0, 0, 0, u0, v0, 255, 255, 255, 255}); sv.push_back({d.x, d.y, d.z, 0, 0, 0, u0, v1, 255, 255, 255, 255}); sv.push_back({c.x, c.y, c.z, 0, 0, 0, u1, v1, 255, 255, 255, 255});
  }
  skyMesh = makeMesh(sv);
  std::vector<Vert> gv; { float G = 3200; V3 a(-G / 2, 0, G / 2), b(G / 2, 0, G / 2), c(G / 2, 0, -G / 2), d(-G / 2, 0, -G / 2); float t = 64;
    pushTri(gv, a, b, c, 0xffffff, 0, 0, t, 0, t, t); pushTri(gv, a, c, d, 0xffffff, 0, 0, t, t, 0, t); }
  groundMesh = makeMesh(gv);
  pFire.init(560, true, true); pSmoke.init(340, false, true); pRing.init(24, true); pGlow.init(520, true);
}
static int glEpoch = 0;
static void gfxLost() {
  glEpoch++;
  tSoft = tRing = tWhite = tFont = tPuffS = tPuffF = tGlow = tRingS = tDet = 0; tSky = 0; skyMesh = Mesh(); groundMesh = Mesh(); fbo = fbTex = fbDepth = 0; fbW = fbH = 0; uvbo = 0; shFbo = shTex = shDepth = 0; shN = 0; pfbo = pfTex = 0; pfW = pfH = 0; uLocN = 0;
  pFire.lost(); pSmoke.lost(); pRing.lost(); pGlow.lost(); progW = progP = progS = progU = progF = progSh = 0;
}
