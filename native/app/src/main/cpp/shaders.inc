// ---- shaders.inc: every GLSL program of the renderer. Included from gfx.inc.
// The scene buffer is plain RGBA8 (works on every GLES2 phone) but holds a high-dynamic-range picture: lighting is computed in linear light, then stored as
// sqrt(linear * 0.4), so values up to 2.5x white survive until the post pass, which decodes them, adds bloom and tone-maps with the ACES curve.
// The alpha channel of opaque surfaces keeps their (log) distance; the post pass needs it for motion blur.
#define GLSL_HP "#ifdef GL_FRAGMENT_PRECISION_HIGH\nprecision highp float;\n#define HP highp\n#else\nprecision mediump float;\n#define HP mediump\n#endif\n"

// ---------- world shader, compiled in three variants so each surface only pays for what it uses: GROUND, WATER, OBJECT (planes, trees, props)
static const char* WVS =
  "attribute vec3 a_pos;attribute vec3 a_nrm;attribute vec2 a_uv;attribute vec4 a_col;\n"
  "uniform mat4 u_vp;uniform mat4 u_model;uniform vec3 u_vx;uniform mat4 u_shVP;uniform vec3 u_cam;uniform vec3 u_sunD;\n"   // u_vx: x = time, y = water level (water pass), z = 1 on frozen lakes
  "varying vec3 v_nrm;varying vec3 v_pos;varying vec2 v_uv;varying vec4 v_col;varying float v_wd;varying vec4 v_sh;\n"
  "#ifdef RINGS\n"
  "uniform vec4 u_mor;vec3 g_nrm;vec4 g_col;\n"   // a terrain ring hands over to the coarser one: shape, normal, colour and rockiness glide together (packing: terrainVerts)
  "float ring(){vec2 dd=abs(a_pos.xz-u_mor.xy);float k=clamp((max(dd.x,dd.y)-u_mor.z)/(u_mor.w-u_mor.z),0.0,1.0);float q=a_uv.y;float rk=floor(q/262144.0);q-=rk*262144.0;float qz=floor(q/512.0);vec2 cn=vec2(q-qz*512.0,qz)/255.5-1.0;\n"
  " float c=a_nrm.y;float cr=floor(c/65536.0);c-=cr*65536.0;float cg=floor(c/256.0);vec2 n=mix(a_nrm.xz,cn,k);g_nrm=vec3(n.x,sqrt(max(1.0-dot(n,n),0.0)),n.y);g_col=mix(a_col,vec4(vec3(cr,cg,c-cg*256.0)/255.0,rk/63.0),k);return mix(a_pos.y,a_uv.x,k);}\n"
  "#endif\n"
  "void main(){vec3 ap=a_pos,an=a_nrm;vec4 ac=a_col;\n"
  "#ifdef RINGS\n"
  " if(u_mor.w>0.0){ap.y=ring();an=g_nrm;ac=g_col;}\n"
  "#endif\n"
  " vec4 w=u_model*vec4(ap,1.0);v_wd=0.0;\n"
  "#ifdef FOLIAGE\n"
  "vec3 fn=a_nrm;\n"
  " if(a_nrm.y<-1.5){v_wd=1.0;vec3 f=w.xyz-u_cam;vec3 rt=normalize(vec3(-f.z,0.0,f.x));vec3 uv=normalize(cross(rt,normalize(f)));uv=normalize(mix(vec3(0.0,1.0,0.0),uv.y<0.0?-uv:uv,.6));w.xyz+=rt*a_nrm.x+uv*a_nrm.z;fn=normalize(rt*sign(a_nrm.x)*.75+vec3(0.0,.25+.35*step(.01,a_nrm.z),0.0)-normalize(f)*.45);}\n"             // far tree: one picture turned toward you (and leaning back when you look down on it)
  " {float sw=a_col.a*a_col.a*1.9;float g=sin(u_vx.x*.35+dot(w.xz,vec2(.011,.007)))*.5+.6;w.x+=(sin(u_vx.x*1.5+dot(w.xz,vec2(.13,.07)))+.35*sin(u_vx.x*4.1+w.x*.9+w.y))*sw*g;w.z+=cos(u_vx.x*1.2+dot(w.xz,vec2(.06,.15)))*sw*g*.8;}\n"   // wind: gusts wander over the forest; vertex alpha = how freely this part moves
  "#endif\n"
  "#ifdef WATER\n"                                                                                 // the terrain grid flattened to the water level; depth below it kept for shore shading
  " v_wd=u_vx.y-ap.y;w.y=u_vx.y;\n"
  " {float d=length(w.xz-u_cam.xz);float k=smoothstep(270.0,60.0,d)*clamp(v_wd*.12,0.0,1.0)*(1.0-u_vx.z);float t=u_vx.x;\n"      // rolling swell near you (fades out before the next grid ring, so rings never crack)
  "  float h=sin(dot(w.xz,vec2(.071,.043))+t*1.05)*.55+sin(dot(w.xz,vec2(-.052,.092))+t*1.3)*.4+sin(dot(w.xz,vec2(.148,-.071))+t*1.75)*.22;w.y+=h*k;}\n"
  "#endif\n"
  " v_pos=w.xyz;v_nrm=mat3(u_model)*an;v_uv=a_uv;v_col=ac;gl_Position=u_vp*w;\n"
  " v_sh=u_shVP*vec4(w.xyz+normalize(v_nrm)*.9,1.0);\n"
  "#ifdef FOLIAGE\n"
  " v_nrm=fn;v_sh=u_shVP*vec4(w.xyz+u_sunD*7.0,1.0);\n"                                                       // look for shade a little toward the sun: hills and neighbours shade a crown, its own leaves are shaded by the baked depth
  "#endif\n"
  "}\n";
static const char* WFS =
  GLSL_HP
  "uniform vec3 u_tint;uniform vec3 u_emis;uniform float u_alpha;uniform float u_unlit;\n"
  "uniform vec3 u_hemiS;uniform vec3 u_hemiG;uniform vec3 u_sunC;uniform vec3 u_sunD;\n"                   // linear light
  "uniform vec4 u_pl0;uniform vec3 u_plc0;uniform vec4 u_pl1;uniform vec3 u_plc1;\n"
  "uniform vec3 u_fogC;uniform float u_fogD;uniform vec2 u_fg;uniform vec3 u_cam;uniform vec3 u_camF;uniform float u_time;uniform float u_blend;\n"
  "uniform HP sampler2D u_sh;uniform vec4 u_shi;uniform HP sampler2D u_ssh;uniform mat4 u_ssVP;uniform sampler2D u_det;uniform sampler2D u_wx;uniform vec4 u_wxp;uniform sampler2D u_env;\n"
  // u_shi: x = shadow map size, y = strength of the plane's own shadow map, z = 1 when sun shadows are on, w = water level. u_wxp: xy = cloud map offset, z = cloud base height, w = cloud shadow strength
  "varying vec3 v_nrm;varying vec3 v_pos;varying vec2 v_uv;varying mediump vec4 v_col;varying float v_wd;varying vec4 v_sh;\n"
  "float upk(vec4 c){return dot(c,vec4(1.0,1.0/255.0,1.0/65025.0,1.0/16581375.0));}\n"
  "float pcf(HP sampler2D s,vec3 sc,float N,float bias){vec2 p=sc.xy*N-.5;vec2 f=fract(p);vec2 b=(floor(p)+.5)/N;float t=1.0/N;float z=min(sc.z,.9999)-bias;\n"   // 4-tap bilinear PCF
  " float a=step(z,upk(texture2D(s,b))),c=step(z,upk(texture2D(s,b+vec2(t,0.0)))),d=step(z,upk(texture2D(s,b+vec2(0.0,t)))),e=step(z,upk(texture2D(s,b+vec2(t,t))));\n"
  " f=f*f*(3.0-2.0*f);return mix(mix(a,c,f.x),mix(d,e,f.x),f.y);}\n"
  "float sunVis(float ndl){float sh=1.0;\n"
  " if(u_shi.z>.5&&ndl>.002){vec3 sc=v_sh.xyz*.5+.5;float ed=smoothstep(0.0,.08,min(min(sc.x,sc.y),min(1.0-sc.x,1.0-sc.y)));if(ed>0.0)sh=mix(1.0,pcf(u_sh,sc,u_shi.x,.0005),ed);}\n"
  " if(u_shi.y>.01&&ndl>.002){vec3 s2=(u_ssVP*vec4(v_pos+normalize(v_nrm)*.12,1.0)).xyz*.5+.5;if(s2.x>.01&&s2.x<.99&&s2.y>.01&&s2.y<.99&&s2.z>0.0)sh=min(sh,mix(1.0,pcf(u_ssh,s2,512.0,.002),s2.z>1.0?u_shi.y:1.0));}\n"   // sharp shadow of your own plane, on itself and on whatever is below it
  " vec2 cuv=(v_pos.xz+u_sunD.xz*(max(u_wxp.z-v_pos.y,0.0)/max(u_sunD.y,.3))+u_wxp.xy)/4096.0;return sh*(1.0-u_wxp.w*texture2D(u_wx,cuv).g);}\n"          // drifting cloud shadows
  "vec3 envc(vec3 r){return texture2D(u_env,vec2(atan(r.z,r.x)*.1591549,acos(clamp(r.y,-1.0,1.0))*.3183099)).rgb;}\n"
  "#ifdef OPEN\n"   // open world: a map of the lands around you. Lower half: rock colour; upper half: colour of the water, alpha = lava 0, water .5, ice 1
  "uniform sampler2D u_bio;uniform vec3 u_bic;uniform float u_bw;\n"
  "vec4 bioW(vec2 g){vec2 q=clamp((g-u_bic.xy)*u_bic.z,.004,.996);return texture2D(u_bio,vec2(q.x,.5+q.y*.5));}vec3 bioR(vec2 g){vec2 q=clamp((g-u_bic.xy)*u_bic.z,.004,.996);return texture2D(u_bio,vec2(q.x,q.y*.5)).rgb;}\n"
  "#define ROCKC (rockc*rockc)\n"
  "#endif\n"
  "float nightF(){return 1.0-smoothstep(.25,.32,u_hemiS.g);}\n"
  "vec3 plights(vec3 n){vec3 e0=vec3(0.0);if(u_plc0.r>.0005){vec3 d0=u_pl0.xyz-v_pos;float a0=clamp(1.0-length(d0)/u_pl0.w,0.0,1.0);e0=u_plc0*(a0*a0*a0*(max(dot(n,normalize(d0)),0.0)*.85+.15));}vec3 d1=u_pl1.xyz-v_pos;float a1=clamp(1.0-length(d1)/u_pl1.w,0.0,1.0);\n"
  " return e0+u_plc1*mix(1.0,.45,nightF())*(a1*a1*a1*max(dot(n,normalize(d1))*.68+.32,0.0));}\n"   // light 1 = the engine fire: a long source, so it wraps round what it lights
  "#ifdef OPEN\n"
  "float g_lv=0.0;\n"
  "#endif\n"
  "void put(vec3 col,float al,vec3 vd,float dist){\n"                                                       // aerial perspective: near haze takes the colour of the sky, far haze that of the horizon, brighter toward the sun; thinner up high
  " float dep=dot(v_pos-u_cam,u_camF);float hy=max(.5*(v_pos.y+u_cam.y),0.0);float f=1.0-exp(-dist*u_fogD*(.45+.75*exp(-hy*.010))-max(dist-u_fg.x,0.0)*u_fg.y*exp(-hy*.0022));if(u_unlit>1.5)f=0.0;\n"
  "#ifdef OPEN\n"
  " f*=1.0-.45*g_lv;\n"
  "#endif\n"   // glowing lava shows through haze that hides cold ground
  " float sg=max(dot(vd,u_sunD),0.0);sg*=sg*sg;vec3 fc=mix(u_hemiS*.55+u_fogC*.25,u_fogC,f)+u_sunC*(sg*sg)*.16;\n"
  " gl_FragColor=vec4(sqrt(clamp(mix(col,fc,f)*.4,0.0,1.0)),u_blend>.5?al:clamp(log2(1.0+max(dep,0.0)*.125)*.1205,0.0,.996));}\n"

  "#ifdef GROUND\n"
  "uniform sampler2D u_detN;uniform sampler2D u_road;uniform vec2 u_rdo;uniform vec4 u_rwp;uniform vec4 u_rws;\n"
  "#ifndef OPEN\n"
  "#define ROCKC (u_tint*u_tint)\n"
  "#endif\n"
  "float bx1(float x,float a,float w){return 1.0-smoothstep(a-w,a+w,abs(x));}\n"
  "void main(){vec3 rv=v_pos-u_cam;float dist=length(rv);vec3 vd=rv/dist;vec3 n=normalize(v_nrm);vec2 g=v_pos.xz;\n"
  " if(v_pos.y<u_shi.w-15.0){mediump vec3 b=v_col.rgb*v_col.rgb;mediump float e=texture2D(u_det,g*.0191+vec2(.37,.11)).r;b=mix(vec3(dot(b,vec3(.3,.6,.1))),b,.86)*(.33+.36*texture2D(u_det,g*.0023).b)*(.5+e);float dl=max(dot(n,u_sunD),0.0);vec3 h=normalize(u_sunD-vd);\n"
  "  put(b*(u_sunC*dl*.92+mix(u_hemiG,u_hemiS,n.y*.5+.5)*.82)+u_sunC*(pow(max(dot(n,h),0.0),18.0)*dl*(.10+.52*e*e)),1.0,vd,dist);return;}\n"   // perf: bed under 15 m of water or more, which hides all but its tone and shine
  " mediump float nr=1.0-smoothstep(60.0,420.0,dist);mediump float mid=1.0-smoothstep(500.0,2200.0,dist);\n"
  " mediump vec4 dA=vec4(.5),nA=vec4(0.0);if(nr>.0){dA=texture2D(u_det,g*.083);nA=texture2D(u_detN,g*.083)*2.0-1.0;}mediump vec4 dB=texture2D(u_det,g*.0191+vec2(.37,.11));mediump float m1=texture2D(u_det,g*.0023).b,m2=texture2D(u_det,g*.0071+vec2(.21,.63)).b;\n"
  " mediump vec4 nB=vec4(0.0);if(mid>.0)nB=texture2D(u_detN,g*.0191+vec2(.37,.11))*2.0-1.0;\n"
  " mediump float gr=mix(dB.r,dA.r,.6*nr);\n"
  " mediump float rw=v_col.a;mediump float rh=dB.g;mediump vec3 rn=vec3(0.0);float fr=smoothstep(140.0,700.0,dist);\n"
  " if(rw>.04){float sx=step(.5,abs(n.x)/(abs(n.x)+abs(n.z)+.001)+(m2-.5)*.25);vec2 q=mix(v_pos.xy,v_pos.zy,sx);q.x+=m1*22.0;mediump vec4 r1=texture2D(u_det,q*.021),r2=nr>.02?texture2D(u_det,q*.093+.31):vec4(.5),r3=texture2D(u_det,q.yx*vec2(.0083,.0061)+.17);mediump vec4 q1=texture2D(u_detN,q*.021)*2.0-1.0,q3=texture2D(u_detN,q*.0063+.4)*2.0-1.0;\n"   // cliffs: rock projected from the side, so it never smears; three scales, the biggest takes over far away so no pattern repeats
  "  rh=mix(r1.g*.62+r2.g*.38*nr+.19*(1.0-nr),r3.g,.35+.45*fr);vec2 k=q1.zw*(1.0-.6*fr)+q3.zw*(.5+.9*fr);rn=mix(vec3(k.x,k.y,0.0),vec3(0.0,k.y,k.x),sx);}\n"
  " mediump float rk=smoothstep(.32,.62,rw+(rh-.5)*.7*step(.04,rw));\n"
  " mediump vec3 soil=v_col.rgb*v_col.rgb;float sw=smoothstep(.30,.62,min(soil.r,soil.b));soil=mix(vec3(dot(soil,vec3(.3,.6,.1))),soil,.86);soil*=mix(mix(vec3(1.2,1.03,.72),vec3(.82,.98,.92),smoothstep(.3,.7,m2))*(.66+.72*m1),vec3(.94+.12*m1),sw);soil*=1.0+((gr-.5)*1.0*mid+(dB.b-.5)*.35*mid)*(1.0-.78*sw);\n"
  " \n"
  "#ifdef OPEN\n"
  " mediump vec3 rockc=bioR(g);\n"
  "#endif\n"
  " mediump float strata=.5;if(rk>.0)strata=texture2D(u_det,vec2(v_pos.y*.0125+m1*.35,m2*.12)).b;mediump vec3 rock=ROCKC*(.42+1.05*rh)*(.72+.56*strata);\n"
  " mediump vec3 alb=mix(soil,rock,rk);\n"
  " mediump vec4 nC=vec4(0.0);if(fr>.01&&rw<.9)nC=texture2D(u_detN,g*.0037+.6)*2.0-1.0;mediump vec3 gn=vec3(nA.x*nr*.85+nB.x*.75*mid+nC.x*.55*fr,0.0,nA.y*nr*.85+nB.y*.75*mid+nC.y*.55*fr);\n"
  " mediump float lamp=0.0;float rd=texture2D(u_road,(g-u_rdo)/1400.0).r*14.0;if(rd<9.0){float e=rd+(gr-.5)*2.2;float ro=(1.0-smoothstep(3.1,4.3,e))*(1.0-smoothstep(.55,.95,rw));float tr=bx1(rd-1.55,.45,.35);mediump vec3 grv=mix(vec3(.20,.17,.13),vec3(.30,.27,.22),dA.b)*(.8+.4*m2);grv=mix(grv,grv*.66,tr);grv=mix(grv,soil*.8,.45*(1.0-smoothstep(.1,.7,rd))*step(.45,gr));\n"      // gravel road: two worn wheel tracks, grass between, ragged edges
  "  alb=mix(alb,grv,ro);alb*=1.0-.25*bx1(rd-4.8,.6,.9)*(1.0-ro);rk*=1.0-ro;gn*=1.0-.55*ro;}\n"
  " vec2 pl=g-u_rwp.xy;float ru=dot(pl,u_rwp.zw),rv2=dot(pl,vec2(u_rwp.w,-u_rwp.z))*u_rws.w;if(abs(ru)<u_rws.x+30.0&&rv2>-40.0&&rv2<u_rws.z+20.0){float af=max(dist*.0016,.04);\n"      // airbase: runway, taxiways, apron
  "  float rwy=bx1(ru,u_rws.x,af)*bx1(rv2,u_rws.y,af);float tx=max(max(bx1(ru+u_rws.x-12.0,6.0,af),bx1(ru-u_rws.x+12.0,6.0,af)),bx1(ru+20.0,6.0,af))*step(0.0,rv2)*bx1(rv2-22.0,24.0,af);tx=max(tx,bx1(rv2-40.0,6.5,af)*bx1(ru,u_rws.x-6.0,af));float ap=bx1(ru,u_rws.x-14.0,af)*bx1(rv2-74.0,30.0,af);float pv=max(rwy,max(tx,ap));\n"
  "  vec2 sl=abs(fract(vec2(ru,rv2)/vec2(9.0,8.5))-.5);float jn=max(smoothstep(.488,.497,sl.x),smoothstep(.487,.497,sl.y))*nr;mediump vec3 asp=vec3(.052,.054,.058)*(.72+.6*dB.b)*(.85+.3*dA.g),con=vec3(.27,.262,.245)*(.74+.52*dB.b)*(.9+.2*m2)*(1.0-.5*jn);\n"
  "  mediump vec3 pc=mix(con,asp,max(rwy,tx*.85));float sk=rwy*bx1(rv2,5.0,4.5)*smoothstep(u_rws.x-20.0,u_rws.x-70.0,abs(ru))*smoothstep(u_rws.x-150.0,u_rws.x-90.0,abs(ru));pc*=1.0-.45*sk*(.5+gr);\n"           // tyre marks where they touch down
  "  float ln=rwy*bx1(rv2,.42,af)*step(fract(ru/22.0),.55)*step(abs(ru),u_rws.x-34.0);ln=max(ln,rwy*bx1(abs(rv2)-u_rws.y+1.3,.35,af));float en=u_rws.x-abs(ru);ln=max(ln,rwy*step(5.0,en)*step(en,24.0)*bx1(fract(rv2/3.0)-.5,.28,af*.3)*step(abs(rv2),u_rws.y-2.0));ln=max(ln,rwy*bx1(en-52.0,8.0,af)*bx1(abs(rv2)-5.0,1.4,af));\n"
  "  float yl=max(bx1(rv2-40.0,.18,af)*bx1(ru,u_rws.x-12.0,af),bx1(ru+20.0,.18,af)*bx1(rv2-22.0,18.0,af));yl=max(yl,ap*bx1(rv2-47.0,.12,af));float wr=.55+.45*smoothstep(.3,.6,dA.r*.5+dB.r*.5);pc=mix(pc,vec3(.62),ln*wr);pc=mix(pc,vec3(.55,.36,.05),yl*wr);\n"
  "  float ls=bx1(fract(ru/24.0)-.5,.02+.0006*dist*.04,.012)*bx1(abs(rv2)-u_rws.y-1.2,.45,.3)*step(abs(ru),u_rws.x+1.0);lamp=ls;float ed=smoothstep(0.0,1.0,pv);alb=mix(alb*(1.0-.28*max(bx1(ru,u_rws.x+6.0,6.0)*bx1(rv2,u_rws.y+4.0,4.0),0.0)),pc,ed);rk*=1.0-ed;gn*=1.0-.88*ed;}\n"
  " n=normalize(n+mix(gn,rn*1.25*max(mid,.55*fr),rk));\n"
  " float wl=v_pos.y-u_shi.w;float wet=(1.0-smoothstep(.2,3.2,wl+(m2-.5)*1.5));alb*=mix(1.0,.5,wet);\n"
  "#ifdef OPEN\n"
  " {float rw=u_bw*(1.0-.55*smoothstep(.0,.55,1.0-n.y));alb*=1.0-.40*rw;wet=max(wet,rw*(.55+.45*smoothstep(.42,.60,m2)));}\n"   // rain darkens the ground and leaves a shine in the hollows
  "#endif\n"                    // wet shoreline
  " \n"
  " mediump float ndl=max(dot(n,u_sunD),0.0);float sv=sunVis(ndl);mediump float ao=mix(1.0,(.45+.75*mix(gr,rh,rk)),mid*.8);\n"
  " mediump vec3 amb=mix(u_hemiG,u_hemiS,n.y*.5+.5)*ao;vec3 l=u_sunC*(ndl*sv)+amb+plights(n);\n"
  " if(wl<0.0){float c1=texture2D(u_det,g*.045+vec2(u_time*.018,u_time*.011)).b,c2=texture2D(u_det,g*.052-vec2(u_time*.014,u_time*.02)).b;l+=u_sunC*pow(1.0-abs(c1-c2),14.0)*.7*smoothstep(-14.0,-.5,wl)*sv;}\n"   // sunlight dancing on the lake bed
  " mediump vec3 col=alb*l;vec3 h=normalize(u_sunD-vd);col+=u_sunC*pow(max(dot(n,h),0.0),40.0)*ndl*sv*(wet*.5+rk*.05+sw*.25);col+=lamp*vec3(1.6,1.45,1.0);\n"
  " put(col,1.0,vd,dist);}\n"
  "#endif\n"

  "#ifdef WATER\n"
  "uniform vec3 u_vx;uniform sampler2D u_wav;\n"
  "#ifndef OPEN\n"
  "#define WATC u_tint\n"
  "#endif\n"
  "void main(){if(v_wd<0.0)discard;vec3 rv=v_pos-u_cam;float dist=length(rv);vec3 vd=rv/dist;vec2 g=v_pos.xz;float t=u_time,dd=v_wd;\n"
  "#ifdef OPEN\n"
  " vec4 bw=bioW(g);float lava=smoothstep(.35,.27,bw.a),ice=smoothstep(.65,.73,bw.a);vec3 WATC=bw.rgb;\n"
  "#else\n"
  " float lava=step(.3,u_emis.r),ice=u_vx.z;\n"
  "#endif\n"
  " float fr1=1.0-smoothstep(90.0,900.0,dist),fr2=1.0-smoothstep(30.0,300.0,dist);\n"
  " vec4 w1=texture2D(u_wav,g*.0052+vec2(t*.0062,t*.0038)),w2=texture2D(u_wav,vec2(g.y,-g.x)*.0168+vec2(-t*.013,t*.0165)),w3=texture2D(u_wav,g*.061+vec2(t*.041,-t*.033));\n"
  " vec2 s=(w1.xy-.5)*.55+(w2.xy-.5)*(.25+.55*fr1)+(w3.xy-.5)*.65*fr2;s*=mix(1.0,.12,ice)*smoothstep(0.0,3.0,dd+.6);vec3 n=normalize(vec3(-s.x,1.0,-s.y));\n"
  " float hgt=w1.b*.6+w2.b*.4;float ndv=max(dot(n,-vd),0.0);float F=.02+.98*pow(1.0-ndv,5.0);F*=mix(.75,1.0,fr1);\n"
  " float sv=sunVis(1.0);vec3 r=reflect(vd,n);r.y=abs(r.y)+.02;vec3 sky=envc(normalize(r));sky=sky*sky*2.5;\n"
  " vec3 lit=u_sunC*(.35+.65*max(u_sunD.y,0.0))*sv+u_hemiS*1.1+plights(n);\n"
  " float ab=1.0-exp(-dd*.15);vec3 deep=WATC*WATC;vec3 body=mix(deep*vec3(.55,1.0,.95)+vec3(0.0,.035,.03),deep*vec3(.10,.24,.42),1.0-exp(-dd*.085))*lit*.62;\n"   // clear turquoise shallows that sink into deep blue
  " body+=deep*vec3(.3,.9,.75)*u_sunC*sv*(smoothstep(.5,.95,hgt)*.22*(.3+pow(max(dot(vd,u_sunD),0.0),3.0)));\n"                       // light coming through the wave crests
  " vec3 h=normalize(u_sunD-vd);float nh=max(dot(n,h),0.0);float gl=pow(nh,mix(160.0,620.0,fr1))*mix(5.0,14.0,fr1)*mix(1.0,.30,nightF())+pow(nh,36.0)*.16;\n"                              // sun glitter: tight hot sparkles in a broad soft road of light
  " vec3 col=mix(body,sky,F)+u_sunC*gl*sv*(.25+.75*F)*mix(1.0,.35,ice);\n"
  " float fz=w3.a*.55+w2.a*.45;float roll=sin(dd*1.15-t*1.25+w1.b*7.0)*.5+.5;float foam=smoothstep(900.0,250.0,dist)*smoothstep(3.4,.1,dd)*smoothstep(.36,.62,fz+roll*.28-dd*.06)+smoothstep(.45,0.0,dd)*.8*fr1;\n"
  " foam+=smoothstep(.73,.92,hgt)*smoothstep(.5,.72,fz)*.55*fr1*smoothstep(5.0,14.0,dd);foam=clamp(foam,0.0,1.0)*(1.0-ice)*(1.0-lava);col=mix(col,vec3(.82,.88,.9)*(lit*.42),foam);\n"
  " if(u_plc1.r+u_plc1.g+u_plc1.b>.01){vec3 fd=u_pl1.xyz-v_pos;float fl=length(fd);float fc=max(dot(normalize(vec3(r.x,abs(r.y),r.z)),fd/fl),0.0);float fr=clamp(1.0-fl/110.0,0.0,1.0);float fg=(pow(fc,14.0)*.16+pow(fc,70.0)*.95)*fr*fr*(.30+.70*F);float pa=clamp(1.0-fl/(u_pl1.w*1.25),0.0,1.0);{float sl=max(dot(normalize(vec3(-s.x*2.4,1.0,-s.y*2.4)),fd/fl),0.0);fg+=mix(pa*pa*mix(1.0,.16,smoothstep(.36,.56,u_hemiS.g))*(.04+.90*smoothstep(.42,.80,hgt+(w3.b-.5)*.35*fr2)),pa*pa*pa*sl*sl*(.05+.95*smoothstep(.40,.95,w2.b*.45+w3.b*.55*fr2+.22*(1.0-fr2))),nightF());}col+=u_plc1*fg*(1.0-lava);gl+=fg;}\n"   // engine fire mirrored in the waves: a broken streak that tightens as you come down
  " float al=clamp(max(max(ab*u_alpha+.04,F),foam)+gl*.3,0.0,1.0);\n"
  " if(ice>.5){float ck=1.0-smoothstep(0.0,.045,abs(w1.b-w2.b));vec3 ic=mix(vec3(.30,.47,.60),vec3(.62,.74,.82),smoothstep(.35,.65,w1.a*.5+w2.a*.5));col=mix(ic*lit*.55+vec3(.35)*ck*lit*.3,sky,F*.7+.05)+u_sunC*gl*sv*.25;al=.96;}\n"      // frozen lakes: clouded ice with pale cracks
  " if(lava>.5){float c=abs(w1.b-w2.b*.9-.02);float k=1.0-smoothstep(0.0,.2,c+.05*w3.b);vec3 hot=mix(vec3(.05,.008,.002),vec3(2.4,.42,.03),k*k)+vec3(1.6,1.0,.25)*pow(k,9.0);col=hot*(.85+.15*sin(t*1.3+w1.b*9.0))+u_hemiS*.02;al=1.0;}\n"       // lava: dark crust, glowing cracks
  "#ifdef OPEN\n"
  " g_lv=lava;\n"
  "#endif\n"
  " put(col,al,vd,dist);}\n"
  "#endif\n"

  "#ifdef OBJECT\n"
  "uniform sampler2D u_tex;uniform float u_useTex;uniform float u_useVC;uniform float u_macro;uniform sampler2D u_hul;uniform mat4 u_model;\n"
  "void main(){vec3 rv=v_pos-u_cam;float dist=length(rv);vec3 vd=rv/dist;\n"
  " vec3 alb=u_tint;if(u_useTex>.5)alb*=texture2D(u_tex,v_uv).rgb;if(u_useVC>.5)alb*=v_col.rgb;\n"
  " if(u_unlit>.5){vec3 q=alb+u_emis;put(q*q*1.35,u_alpha,vd,dist);return;}\n"
  " alb*=alb;vec3 n=normalize(v_nrm);if(!gl_FrontFacing)n=-n;vec3 h=normalize(u_sunD-vd);vec3 col;float al=u_alpha;\n"
  " if(u_macro>2.5){float gls=.55,tone=.5;float glass=0.0,bare=0.0,matt=0.0;\n"                                    // painted metal. Vertex alpha = finish: 1 paint, .94 canopy glass, .88 bare metal, .82 matt black
  "  if(u_macro>3.5){float a=v_col.a;glass=step(.91,a)*step(a,.97);bare=step(.85,a)*step(a,.91);matt=step(a,.85);mediump vec4 t=texture2D(u_hul,v_uv);tone=t.b;gls=t.a;\n"
  "   vec3 ty=normalize(u_model[1].xyz);vec3 tx=normalize(cross(ty,n)+vec3(1e-4));n=normalize(n+(tx*(t.r*2.0-1.0)+ty*(t.g*2.0-1.0))*(1.0-glass)*.75);}\n"
  "  float ndl=max(dot(n,u_sunD),0.0);float sv=sunVis(ndl)*smoothstep(.01,.17,ndl);mediump vec3 amb=mix(u_hemiG,u_hemiS,n.y*.5+.5);\n"
  "  vec3 l=u_sunC*(ndl*sv)+amb+u_hemiS*.10*max(dot(n,-u_camF),0.0)+plights(n);alb*=mix(1.0,tone*tone*4.0,(1.0-glass)*.9);\n"
  "  float nh=max(dot(n,h),0.0),ndv=max(dot(n,-vd),0.0);float F=pow(1.0-ndv,5.0);vec3 e=envc(reflect(vd,n));e=e*e*2.5;\n"
  "  float kd=.80-.46*bare;vec3 sp=mix(vec3(.04),alb,.20+.72*bare);float re=(.35+.75*gls)*(1.0-.85*matt),tight=(.15+1.5*gls*gls)*(1.0-matt);\n"
  "  if(glass>.5){float up=clamp(n.y*.5+.5,0.0,1.0);kd=.35+.25*up;float th=step(u_alpha,.25);sp=vec3(.12+.30*th)+alb*.25;re=1.0;tight=3.2;al=clamp(max(u_alpha,mix(.38,.22,th)+(.55+.25*th)*F),0.0,1.0);}\n"      // the cockpit shows darkly through the tint; sky and sun lie on top
  "  col=alb*l*kd+e*(sp*.85+F*mix(.30,.95,glass)*re)*mix(.65,1.0,sv)*(1.0-.85*matt)+u_sunC*sv*(sp+F*.5)*(pow(nh,22.0)*.5*re+pow(nh,mix(90.0,240.0,max(gls,glass)))*3.4*tight)*step(.001,ndl)+u_emis*u_emis*1.6;\n"
  "  vec3 fd=u_pl1.xyz-v_pos;float fl=length(fd);float fa=clamp(1.0-fl/u_pl1.w,0.0,1.0);float fs=max(dot(reflect(vd,n),fd/fl),0.0);col+=u_plc1*(sp*.6+.10+F*.5)*(fa*fa*(pow(fs,5.0)*.55+pow(fs,30.0)*1.6)*(1.0-.8*matt))+(alb+.035)*u_plc1*(mix(fa*fa*(dot(n,fd/fl)*.45+.55)*1.15,max(dot(n,fd/fl)*.75+.25,0.0)*1.15/(1.0+fl*fl*.036),nightF())*(1.0-.6*matt))+vec3(.55,.72,1.0)*(nightF()*(.10*pow(1.0-ndv,3.0)+.012));}\n"   // the fire mirrored in paint and glass
  " else{vec3 an=abs(n);vec2 q=an.y>.6?v_pos.xz:an.x>an.z?v_pos.zy:v_pos.xy;mediump vec4 d1=texture2D(u_det,q*.031),d2=texture2D(u_det,q*vec2(.11,.017)+.37);\n"       // concrete, painted steel, soil: weathered with stains and streaks
  "  float ndl=max(dot(n,u_sunD),0.0);float sv=sunVis(ndl);mediump vec3 amb=mix(u_hemiG,u_hemiS,n.y*.5+.5);alb*=(.62+.76*d1.b)*(.80+.40*d2.b)*(.9+.2*d1.r);\n"
  "  vec3 l=u_sunC*(ndl*sv)+amb+u_hemiS*.10*max(dot(n,-u_camF),0.0)+plights(n);col=alb*l+u_emis*u_emis*1.6+u_sunC*pow(max(dot(n,h),0.0),24.0)*.04*sv*ndl;}\n"
  " put(col,al,vd,dist);}\n"
  "#endif\n"

  "#ifdef FOLIAGE\n"
  "uniform sampler2D u_tex;\n"
  "void main(){mediump vec4 t=texture2D(u_tex,v_uv);if(t.a<.5)discard;vec3 rv=v_pos-u_cam;float dist=length(rv);vec3 vd=rv/dist;vec3 n=normalize(v_nrm);\n"
  " mediump vec3 leaf=v_col.rgb*v_col.rgb*(.25+1.55*t.r*t.r+.35*t.r);mediump vec3 alb=mix(leaf,u_tint*u_tint*(.25+1.3*t.r*t.r),t.g);mediump float raw=dot(n,u_sunD);float sv=.22+.78*sunVis(1.0);\n"
  " if(u_emis.r>.01)alb=mix(alb,vec3(.62,.68,.78),u_emis.r*(1.0-t.g)*smoothstep(.30-.08*v_wd,.72-.18*v_wd,t.r)*smoothstep(-.25,.45,n.y+t.r*.3));\n"     // snow lies on the bright, upper parts
  " mediump float ndl=clamp(raw*.72+.28,0.0,1.0);mediump vec3 amb=mix(u_hemiG,u_hemiS,n.y*.5+.5)*.80;mediump vec3 col=alb*(u_sunC*(ndl*ndl*.55+ndl*.45)*sv+amb+plights(n));\n"
  " col+=leaf*vec3(1.15,1.2,.45)*u_sunC*t.b*(1.0-t.g)*sv*(pow(max(dot(vd,u_sunD),0.0),5.0)*.75+.16*max(-raw,0.0));\n"               // leaves glow when the sun stands behind them
  " vec3 h=normalize(u_sunD-vd);col+=u_sunC*pow(max(dot(n,h),0.0),18.0)*.035*sv*(1.0-t.g);\n"                                     // waxy sheen
  " put(col,1.0,vd,dist);}\n"
  "#endif\n";

// ---------- shadow-map program: same vertex layout and sway as the world shader, writes depth packed into RGBA8. Its uniform locations are swapped into wU[]
// while a shadow pass runs, so the ordinary draw code works unchanged (glUniform on a missing uniform is a no-op).
static const char* SHVS =
  "attribute vec3 a_pos;attribute vec3 a_nrm;attribute vec2 a_uv;attribute vec4 a_col;uniform mat4 u_vp;uniform mat4 u_model;uniform vec3 u_vx;uniform vec4 u_mor;\n"
  "#ifdef FOLIAGE\n"
  "varying vec2 v_uv;uniform vec3 u_cam;\n"
  "#endif\n"
  "void main(){vec3 ap=a_pos;if(u_mor.w>0.0){vec2 dd=abs(a_pos.xz-u_mor.xy);ap.y=mix(a_pos.y,a_uv.x,clamp((max(dd.x,dd.y)-u_mor.z)/(u_mor.w-u_mor.z),0.0,1.0));}vec4 w=u_model*vec4(ap,1.0);\n"
  "#ifdef FOLIAGE\n"
  " v_uv=a_uv;\n"
  " if(a_nrm.y<-1.5){vec3 f=w.xyz-u_cam;vec3 rt=normalize(vec3(-f.z,0.0,f.x));vec3 uv=normalize(cross(rt,normalize(f)));uv=normalize(mix(vec3(0.0,1.0,0.0),uv.y<0.0?-uv:uv,.6));w.xyz+=rt*a_nrm.x+uv*a_nrm.z;}\n"
  "#endif\n"
  " gl_Position=u_vp*w;}\n";
static const char* SHFS =
  GLSL_HP
  "uniform float u_alpha;uniform float u_unlit;\n"
  "#ifdef FOLIAGE\n"
  "uniform sampler2D u_tex;varying vec2 v_uv;\n"
  "#endif\n"
  "void main(){if(u_alpha<.99||u_unlit>.5)discard;\n"
  "#ifdef FOLIAGE\n"
  " if(texture2D(u_tex,v_uv).a<.5)discard;\n"
  "#endif\n"
  " vec4 e=fract(min(gl_FragCoord.z,.99999)*vec4(1.0,255.0,65025.0,16581375.0));gl_FragColor=e-e.yzww*vec4(1.0/255.0,1.0/255.0,1.0/255.0,0.0);}\n";

// ---------- plain billboards and ribbons: tracers, glows, rings, vapour trails. u_gain > 1 pushes them past white so they bloom.
static const char* PVS =
  "attribute vec3 a_pos;attribute vec2 a_uv;attribute vec4 a_col;uniform mat4 u_vp;uniform vec3 u_cam;\n"
  "varying vec2 v_uv;varying vec4 v_col;varying float v_dep;\n"
  "void main(){v_uv=a_uv;v_col=a_col;v_dep=length(a_pos-u_cam);gl_Position=u_vp*vec4(a_pos,1.0);}\n";
static const char* PFS =
  GLSL_HP "uniform sampler2D u_tex;uniform float u_fogD;uniform vec2 u_fg;uniform float u_gain;varying vec2 v_uv;varying vec4 v_col;varying float v_dep;\n"
  "void main(){vec4 t=texture2D(u_tex,v_uv);float a=v_col.a*t.a*exp(-u_fogD*.5*v_dep-max(v_dep-u_fg.x,0.0)*u_fg.y*.35);if(a<.004)discard;gl_FragColor=vec4(min(v_col.rgb*t.rgb*(.632*u_gain),1.0),a);}\n";

// ---------- volumetric puffs: smoke, dust, spray and fireballs in one depth-sorted, premultiplied pass. Every puff carries a baked normal and how deep each point lies
// between its billows, so it is lit by the sun like a solid heap. v_l.w = how hot it still is: a hot puff glows through its creases first white-yellow, then orange, then
// deep red, while soot closes over the billows; at 0 it is plain smoke. One puff lives through all of it, so a blast needs far fewer of them than fire and smoke apart.
#define GLSL_HEAT "vec3 heatC(float g){return vec3(2.30,1.30,.42)*vec3(smoothstep(.05,.62,g),smoothstep(.08,.98,g)*smoothstep(.0,.55,g),smoothstep(.50,1.15,g));}\n"
static const char* VVS =
  "attribute vec3 a_pos;attribute vec2 a_uv;attribute vec4 a_col;attribute vec4 a_l;uniform mat4 u_vp;uniform vec3 u_cam;\n"
  "varying vec2 v_uv;varying vec4 v_col;varying vec4 v_l;varying float v_dep;\n"
  "void main(){v_uv=a_uv;v_col=a_col;v_l=vec4(a_l.xyz*2.0-1.0,a_l.w);v_dep=length(a_pos-u_cam);gl_Position=u_vp*vec4(a_pos,1.0);}\n";
static const char* VFS =
  GLSL_HP "uniform sampler2D u_tex;uniform vec3 u_fogC;uniform float u_fogD;uniform vec2 u_fg;uniform vec3 u_sunC;uniform vec3 u_hemiS;uniform vec3 u_hemiG;varying vec2 v_uv;varying vec4 v_col;varying vec4 v_l;varying float v_dep;\n"
  GLSL_HEAT
  "void main(){vec4 t=texture2D(u_tex,v_uv);float h=v_l.w;float a=t.a*v_col.a;a*=1.0-.55*(1.0-v_col.a)*(1.0-t.b);if(a<.005)discard;\n"
  " vec3 n=vec3(t.rg*2.0-1.0,0.0);n.z=sqrt(max(1.0-dot(n.xy,n.xy),0.0));float w=clamp(dot(n,v_l.xyz)*.62+.38,0.0,1.0);float thru=(1.0-t.a)*max(-v_l.z,0.0)*.9;float occ=.30+.70*t.b;\n"
  " vec3 c=v_col.rgb*v_col.rgb;c*=(u_sunC*(w*w*occ*1.20+thru)*.85+mix(u_hemiG,u_hemiS,.7)*(occ*occ*1.75))*(1.0-.75*h);\n"
  " if(h>.004)c+=heatC(h*(1.34-.92*t.b*(1.25-.45*h))*(.45+.55*t.a));\n"
  " c=mix(c,u_fogC,1.0-exp(-u_fogD*.7*v_dep-max(v_dep-u_fg.x,0.0)*u_fg.y));gl_FragColor=vec4(sqrt(clamp(c*.4,0.0,1.0))*a,a);}\n";

// ---------- smoke ribbons (vfx.inc): the trails of missiles, burning wreckage and damaged planes, one unbroken strip each. v_uv: metres along, -1..1 across. v_l: sun across / toward you, heat, age 0..1
static const char* TFS =
  GLSL_HP "uniform sampler2D u_det;uniform vec3 u_fogC;uniform float u_fogD;uniform vec2 u_fg;uniform vec3 u_sunC;uniform vec3 u_hemiS;uniform vec3 u_hemiG;varying vec2 v_uv;varying vec4 v_col;varying vec4 v_l;varying float v_dep;\n"
  GLSL_HEAT
  "void main(){float v=v_uv.y,age=v_l.w;float n=texture2D(u_det,vec2(v_uv.x*.021,v*.10+.3)).b*.62+texture2D(u_det,vec2(v_uv.x*.067+.4,v*.21)).b*.38;\n"
  " float e=abs(v)+(n-.5)*(.55+1.25*age);float a=v_col.a*smoothstep(1.0,.30,e)*mix(1.0,smoothstep(.22,.62,n+.22*(1.0-age)),min(1.0,age*1.3));if(a<.005)discard;\n"
  " float z=sqrt(max(1.0-v*v,0.0));float w=clamp((v*v_l.x+z*v_l.y+(n-.5)*1.1)*.62+.38,0.0,1.0),h=v_l.z*.5+.5;\n"
  " vec3 c=v_col.rgb*v_col.rgb*(u_sunC*(w*w*.95+.22)+mix(u_hemiG,u_hemiS,.7)*(1.0+1.1*n))*(1.0+.75*smoothstep(.70,.92,v_col.r));if(h>.004)c=c*(1.0-.7*h)+heatC(h*(1.45-.8*n)*(1.0-.35*abs(v)));\n"
  " c=mix(c,u_fogC,1.0-exp(-u_fogD*.7*v_dep-max(v_dep-u_fg.x,0.0)*u_fg.y));gl_FragColor=vec4(sqrt(clamp(c*.4,0.0,1.0))*a,a);}\n";

// ---------- energy shell: the shield bubble and the waves of the nova and of a dying boss. Bright only where you look along its skin. u_c: colour, strength; u_k: rim sharpness, time, ripple
static const char* RFS =
  GLSL_HP "uniform vec3 u_cam;uniform vec4 u_c;uniform vec3 u_k;uniform sampler2D u_det;varying vec3 v_pos;varying vec3 v_n;varying vec2 v_uv;\n"
  "void main(){vec3 nn=normalize(v_n);float dd=dot(nn,normalize(v_pos-u_cam)),r=1.0-abs(dd),b=u_k.x<0.0?max(1.0-2.4*abs(nn.y+.12),0.0):0.0;float n=texture2D(u_det,vec2(v_uv.x*3.0+u_k.y*.05,v_uv.y*1.5-u_k.y*.11)).b;float n2=texture2D(u_det,vec2(v_uv.x*7.0-u_k.y*.13,v_uv.y*3.0)).b;\n"
  " float vein=smoothstep(.10,.0,abs(n-n2));float a=u_c.a*(pow(r,abs(u_k.x))*(.65+.7*n)+vein*(.03+.38*r*r+.45*u_k.z)+.02+.08*u_k.z+b*b*(.45+.9*n));if(a<.004)discard;gl_FragColor=vec4(sqrt(clamp((u_c.rgb*(1.0+1.2*vein)+vec3(.5)*pow(r,6.0))*.6,0.0,1.0)),min(a,.9));}\n";

// ---------- weather: a box of drops, flakes, sand grains or sparks that travels with the camera. All of it moves in the vertex shader from one fixed buffer, so it costs the CPU nothing.
static const char* XVS =
  "attribute vec3 a_pos;attribute vec3 a_uv;uniform mat4 u_vp;uniform vec3 u_cam;uniform vec3 u_o;uniform vec3 u_v;uniform vec4 u_b;uniform vec4 u_s;varying vec3 v_q;\n"   // u_o: drift, u_v: streak in metres, u_b: box size + half width of one grain, u_s: sway, its time, shortest length, -
  "void main(){vec3 p=fract(a_pos+u_o)-.5;vec3 r=p*u_b.xyz+sin(a_pos.zxy*43.0+u_s.y*(1.0+a_pos.yzx))*u_s.x;float d=length(r);vec3 m=abs(p);\n"
  " float sz=u_b.w*(.55+.9*a_uv.z);vec3 dr=normalize(u_v+vec3(0.0,-1e-4,0.0));vec3 sd=normalize(cross(dr,r)+vec3(1e-5));\n"
  " v_q=vec3(a_uv.xy,smoothstep(.5,.36,max(m.x,max(m.y,m.z)))*smoothstep(2.0,8.0,d));gl_Position=u_vp*vec4(u_cam+r+sd*(a_uv.x*sz)+(u_v+dr*(sz*u_s.z))*(a_uv.y*.5),1.0);}\n";
static const char* XFS = GLSL_HP "uniform vec4 u_c;uniform float u_glow;varying vec3 v_q;void main(){vec2 q=1.0-v_q.xy*v_q.xy;float a=max(q.x,0.0)*max(q.y,0.0)*v_q.z*u_c.a;if(a<.01)discard;gl_FragColor=vec4(sqrt(clamp(u_c.rgb*.4,0.0,1.0))*a,a*(1.0-u_glow));}\n";

// ---------- jet exhaust: burning gas, marched through in a few steps in the flame's own space (x, z in nozzle radii, y = 0 at the nozzle .. 1 at the tip).
// Two scrolling noise reads tear the gas into tongues that open up toward the tip; the core is white-hot with shock diamonds at high thrust, the body burns in the
// colour of the plane and cools into the tail colour. Alpha = how much of the picture behind is covered, so the fire keeps its colour in front of a bright sky.
static const char* JVS = "attribute vec3 a_pos;uniform mat4 u_vp;uniform mat4 u_model;varying vec3 v_p;void main(){v_p=a_pos;gl_Position=u_vp*(u_model*vec4(a_pos,1.0));}\n";
static const char* JFS =
  GLSL_HP "uniform sampler2D u_det;uniform vec3 u_lc;uniform vec4 u_j;uniform vec4 u_c0;uniform vec4 u_c1;uniform float u_n;varying vec3 v_p;\n"   // u_lc: camera in flame space. u_j: length / radius, heat, scroll, steps. u_c0: root colour + seed. u_c1: tail colour + hull radius
  "void main(){vec3 d=v_p-u_lc;float R=u_c1.w;float a=max(dot(d.xz,d.xz),1e-6),b=dot(u_lc.xz,d.xz),q=sqrt(max(b*b-a*(dot(u_lc.xz,u_lc.xz)-R*R),0.0));float t0=(-b-q)/a,t1=(-b+q)/a;\n"
  " float iy=1.0/(abs(d.y)<1e-5?1e-5:d.y);float y0=(-.05-u_lc.y)*iy,y1=(1.05-u_lc.y)*iy;t0=max(max(t0,min(y0,y1)),0.0);t1=min(t1,max(y0,y1));if(t1<=t0)discard;\n"
  " float h=u_j.y,dt=(t1-t0)/u_j.w;float ds=dt*length(d*vec3(1.0,u_j.x,1.0));float T=1.0;vec3 L=vec3(0.0);\n"
  " vec3 p=u_lc+d*(t0+dt*fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715)))));vec3 sp=d*dt;\n"
  " for(int i=0;i<10;i++){if(float(i)>=u_j.w||T<.03)break;float y=clamp(p.y,0.0,1.0),Y=y*u_j.x;\n"
  "  float w=mix(.76,1.10,smoothstep(0.0,.20,y))*(1.0-.58*y*y),rr=length(p.xz)/w,tb=.16+1.15*y;if(rr<1.05+tb){\n"   // outside the reach of the tongues: nothing to look up
  "  vec3 n1=texture2D(u_det,vec2(p.x*.115+u_c0.w,Y*.036-u_j.z)).rgb,n2=texture2D(u_det,vec2(p.z*.150-u_c0.w,Y*.064-u_j.z*1.45)).rgb;float n=(n1.b*.55+n2.b*.45-.5)*1.8,fn=(n1.r+n2.r-1.0);n+=fn*.5;float r=rr+n*tb;\n"
  "  float den=smoothstep(1.05,.50,r)*smoothstep(-.05,.02,p.y)*clamp((1.0-y)*2.4+n*2.4*y,0.0,1.0);\n"
  "  if(den>.004){float core=smoothstep(.80,.05,r);float dia=pow(.5+.5*cos(Y*1.9),4.0)*exp(-y*2.6)*smoothstep(.5,1.0,h)*smoothstep(.62,.08,rr);\n"
  "   float m=smoothstep(.04,.44,y+n*.20+(1.0-core)*.10);vec3 c=u_c0.rgb*((1.0-m)*(1.0-m)*(1.0-m))+u_c1.rgb*m;c*=(.72+.28*h)*(1.0-.15*y)*(.75+.45*core)*(1.0+n*.8);\n"    // filaments: hotter and cooler strands
  "   float hot=smoothstep(.55,.0,r)*(1.0-smoothstep(.05,.24+.36*h,y));{float cool=smoothstep(.16,.85,y+(1.0-core)*.50-n*.18)*u_n;c*=vec3(1.0-.18*cool,1.0-.68*cool,1.0-.85*cool);}hot*=1.0+.95*u_n;c+=mix(u_c0.rgb,mix(vec3(1.0,.82,.50),vec3(1.0,.88,.68),u_n),.25+.6*m)*(hot*(.50+.80*h)+dia*1.4);\n"
  "   float al=1.0-exp(-den*ds*(.50+.8*core+dia)*(.50+.75*h));L+=max(c,vec3(0.0))*(T*al);T*=1.0-al;}}\n"
  "  p+=sp;}\n"
  " float A=1.0-T;if(A<.006)discard;gl_FragColor=vec4(sqrt(clamp(L/A*.4,0.0,1.0))*A,A*(.30+.70*A));}\n";
// ---------- condensation cone around the plane near the speed of sound
static const char* KVS = "attribute vec3 a_pos;attribute vec3 a_nrm;attribute vec2 a_uv;uniform mat4 u_vp;uniform mat4 u_model;varying vec3 v_pos;varying vec3 v_n;varying vec2 v_uv;void main(){vec4 w=u_model*vec4(a_pos,1.0);v_pos=w.xyz;v_n=mat3(u_model)*a_nrm;v_uv=a_uv;gl_Position=u_vp*w;}\n";
static const char* KFS =
  GLSL_HP "uniform vec3 u_cam;uniform vec3 u_col;uniform vec2 u_k;uniform sampler2D u_det;varying vec3 v_pos;varying vec3 v_n;varying vec2 v_uv;\n"    // u_k: strength, time
  "void main(){float y=v_uv.y;float nz=texture2D(u_det,vec2(v_uv.x*2.0,y*.6-u_k.y*1.7)).b*.6+texture2D(u_det,vec2(v_uv.x*5.0,y*1.3-u_k.y*3.1)).b*.4;\n"
  " float rim=1.0-abs(dot(normalize(v_n),normalize(v_pos-u_cam)));float a=smoothstep(0.0,.05,y)*pow(max(1.0-y,0.0),1.15)*(.55+1.5*rim*rim)*smoothstep(.12,.62,nz+.25*(1.0-y));a*=u_k.x;if(a<.004)discard;gl_FragColor=vec4(sqrt(clamp(u_col*.4,0.0,1.0)),min(a,.85));}\n";

// ---------- wake on the water behind a low plane (lowfly.inc). v_w: metres sideways, metres flown, strength, age
static const char* WKVS = "attribute vec3 a_pos;attribute vec4 a_w;uniform mat4 u_vp;varying vec3 v_pos;varying vec4 v_w;void main(){v_pos=a_pos;v_w=a_w;gl_Position=u_vp*vec4(a_pos,1.0);}\n";
static const char* WKFS =
  GLSL_HP "uniform sampler2D u_wav;uniform vec3 u_cam;uniform float u_time;uniform float u_fogD;uniform vec3 u_lit;uniform vec3 u_sky;uniform vec4 u_pl;uniform vec3 u_plc;varying vec3 v_pos;varying vec4 v_w;\n"
  "void main(){float s=max(v_w.z,0.0),g=v_w.w,x=abs(v_w.x);if(s<.006)discard;float half_=2.6+(4.0+9.0*s)*pow(g,.75)+1.6*s;\n"
  " vec4 n1=texture2D(u_wav,v_pos.xz*.043+vec2(u_time*.01,0.0)),n2=texture2D(u_wav,v_pos.zx*.131-vec2(0.0,u_time*.017));float nz=n1.a*.55+n2.a*.45;\n"
  " float d=length(v_pos-u_cam);vec3 fd=u_pl.xyz-v_pos;float fa=clamp(1.0-length(fd)/u_pl.w,0.0,1.0);\n"
  " if(v_w.x>900.0){float t=v_w.x-1000.0;vec4 s1=texture2D(u_wav,vec2(v_w.y*.050,t*.22-g*.42)),s2=texture2D(u_wav,vec2(v_w.y*.170+.3,t*.60-g*1.05));float n=s1.a*.6+s2.a*.4;\n"      // a curtain of spray: dense at the foot, torn into threads at the top
  "  float al=smoothstep(t*.95-.12,t*.95+.42,n+.10)*(1.0-t)*smoothstep(-.02,.30,t)*1.25*smoothstep(0.0,.10,g)*smoothstep(1.25,.45,g)*min(1.0,s*1.5)*.80*exp(-u_fogD*.6*d);if(al<.005)discard;\n"
  "  vec3 c=u_lit*(.72+.5*n)+u_plc*(fa*fa*.7);gl_FragColor=vec4(sqrt(clamp(c*.4,0.0,1.0)),al);return;}\n"
  " float arm=half_*.74+(n1.b-.5)*2.4;float a1=exp(-pow((x-arm)/(.60+.45*s+.5*g),2.0));float mid=exp(-pow(x/(1.0+1.2*s+1.6*g),2.0));\n"
  " vec4 st=texture2D(u_wav,vec2(v_w.y*.022,v_w.x*.16));float lace=nz*.62+st.a*.38;\n"                                               // foam laces: streaks drawn out along the path
  " float th=.70-.25*s+.10*g;float foam=mid*smoothstep(th,th+.30,lace+.16*exp(-g*2.2))*.95+a1*smoothstep(.60-.30*s,.95-.25*s,nz)*exp(-g*.5)*.9;\n"
  " float rp=sin(v_w.x*sign(v_w.x)*1.15-v_w.y*.62+n1.b*3.0)*smoothstep(half_*1.0,half_*.55,x)*smoothstep(.0,.35,g);\n"       // ripples fan out between the arms
  " float fo=clamp(foam*min(1.0,s*1.9)*smoothstep(0.0,.07,g),0.0,.88);float ra=abs(rp)*.34*min(1.0,s*1.8);float a=clamp(fo+ra*(1.0-fo),0.0,1.0)*exp(-u_fogD*.6*d);if(a<.005)discard;\n"
  " vec3 c=mix(rp>0.0?u_sky*.9:u_sky*.10,u_lit*(.7+.45*n2.b)+u_plc*(fa*fa*.55),fo/max(fo+ra*(1.0-fo),.001));gl_FragColor=vec4(sqrt(clamp(c*.4,0.0,1.0)),a);}\n";

// ---------- sky dome: painted gradient, high clouds, stars and far ranges from a texture; the sun (or moon) disc and its glow are added here in HDR. Texture alpha = open sky.
static const char* SVS = "attribute vec3 a_pos;attribute vec2 a_uv;uniform mat4 u_vp;varying vec2 v_uv;varying vec3 v_d;void main(){v_uv=a_uv;v_d=a_pos;gl_Position=(u_vp*vec4(a_pos,1.0)).xyww;}\n";
static const char* SFS = GLSL_HP "uniform sampler2D u_tex;uniform vec3 u_sunD;uniform vec3 u_sunC;uniform float u_disc;uniform float u_star;uniform vec4 u_fk;varying vec2 v_uv;varying vec3 v_d;\n"
  "void main(){vec4 t=texture2D(u_tex,v_uv);vec3 c=t.rgb*t.rgb*1.32;vec3 d=normalize(v_d);float s=max(dot(d,u_sunD),0.0);\n"
  " c+=u_sunC*(pow(s,900.0)*1.6*t.a+pow(s,90.0)*.30*(.4+.6*t.a)+pow(s,10.0)*.07)+u_sunC*smoothstep(u_disc,u_disc+.00012,s)*6.0*t.a;\n"
  " if(u_star>.0&&d.y>.0){vec2 q=vec2(atan(d.z,d.x)+3.2,d.y)*vec2(34.0,44.0);for(int i=0;i<2;i++){vec2 ce=floor(q),f=fract(q);vec3 h3=fract(vec3(ce.xyx)*vec3(.1031,.1030,.0973));h3+=dot(h3,h3.yzx+33.33);vec2 h=fract((h3.xx+h3.yz)*h3.zy);float m=fract(h.x*17.31+h.y*5.7);vec2 e=(f-.15-.7*h)*vec2(sqrt(max(1.0-d.y*d.y,.02))*44.0/34.0,1.0);\n"   // stars: one per cell at most, two sizes; few bright, many faint, slightly blue or amber
  "   c+=mix(vec3(1.0,.82,.62),vec3(.72,.86,1.0),h.y)*(exp(-dot(e,e)*(i==0?900.0:420.0))*(.10+1.9*pow(m,9.0))*step(.35,h.x)*smoothstep(.02,.22,d.y)*t.a*u_star*(1.0-smoothstep(u_disc-.02,u_disc,s)));q=q*2.3+7.7;}}\n"
  " if(u_fk.w>0.0)c=mix(c,u_fk.rgb+u_sunC*(s*s*s*s*s*s*.16),1.0-exp(-u_fk.w/max(d.y+.02,.02)));\n"   // fog option: the lower sky sinks into the same fog as the land
  " float n=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5;gl_FragColor=vec4(sqrt(clamp(c*.4,0.0,1.0))+n*.7/255.0,1.0);}\n";

// ---------- volumetric clouds: ray-marched through a 3D noise volume (packed in a 2D atlas), shaped by a height map of cumulus heaps, lit by marching toward the sun.
// Runs in a small buffer before the scene; the scene then draws it on the plane where the view enters the cloud layer, so hills and planes cover it correctly.
static const char* CVS = "attribute vec2 a_pos;varying vec2 v_p;void main(){v_p=a_pos;gl_Position=vec4(a_pos,0.0,1.0);}\n";
static const char* CFS =
  GLSL_HP "uniform sampler2D u_n;uniform sampler2D u_w;uniform vec3 u_cam;uniform vec3 u_f;uniform vec3 u_r;uniform vec3 u_u;uniform vec3 u_sunD;uniform vec3 u_sunC;uniform vec3 u_amb;uniform vec3 u_ambG;uniform vec3 u_fogC;uniform vec4 u_p;uniform vec4 u_q;uniform vec3 u_fg;varying vec2 v_p;\n"
  // u_p: layer base, layer top, map offset xz. u_q: fog density, time
  "#ifdef OPEN\n"
  "uniform vec2 u_cv;\n"
  "#define CVR w=clamp(w*u_cv.x+u_cv.y,0.0,1.0);\n"
  "#else\n"
  "#define CVR\n"
  "#endif\n"
  "vec2 nz(vec3 p){vec3 q=fract(p);float z=q.y*32.0;float i=min(floor(z),31.0);vec2 uv=(vec2(mod(i,8.0),floor(i/8.0))*64.0+q.xz*62.0+1.0)/vec2(512.0,256.0);vec4 t=texture2D(u_n,uv);return mix(t.rb,t.ga,z-i);}\n"
  "float den(vec3 p){float h=(p.y-u_p.x)/(u_p.y-u_p.x);if(h<=0.0||h>=1.0)return 0.0;float w=texture2D(u_w,(p.xz+u_p.zw)/4096.0).r;CVR float s=w*1.16-h*.86;if(s<=0.02)return 0.0;\n"
  " vec2 n=nz(vec3(p.x,p.y+u_q.y*1.5,p.z)/240.0);s-=(1.0-n.x)*.46*(1.0-.3*h)+(1.0-n.y)*.17;return clamp(s*3.4,0.0,1.0)*smoothstep(0.0,.10,h-(1.0-n.x)*.05);}\n"
  "void main(){vec3 rd=normalize(u_f+u_r*v_p.x+u_u*v_p.y);float ry=abs(rd.y)<.0008?.0008:rd.y;float a=(u_p.x-u_cam.y)/ry,b=(u_p.y-u_cam.y)/ry;float t0=max(min(a,b),45.0),t1=min(max(a,b),u_fg.z);\n"
  " if(t1<=t0){gl_FragColor=vec4(0.0);return;}\n"
  " float dth=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))));float t=t0;float T=1.0,md=0.0,mw=0.0;vec3 L=vec3(0.0);\n"
  " float mu=dot(rd,u_sunD);float ph=.55+.45*mu*mu+1.7*pow(max(mu,0.0),9.0);t+=dth*max(9.0,t*FINE)*1.9;float was=0.0;\n"
  " for(int i=0;i<STEPS;i++){if(t>t1||T<.04)break;vec3 p=u_cam+rd*t;float d=den(p);float st=max(9.0,t*FINE);\n"
  "  if(d>.01&&was<.5){was=1.0;t-=st*1.1;continue;}\n"
  "  if(d>.01){float tau=den(p+u_sunD*18.0)*26.0;\n"
  "#ifndef LOWQ\n"
  "   tau+=den(p+u_sunD*52.0)*48.0;\n"
  "#endif\n"
  "   float h=clamp((p.y-u_p.x)/(u_p.y-u_p.x),0.0,1.0);float sl=exp(-tau*.075)*.92+exp(-tau*.014)*.26;sl*=1.0-.45*exp(-d*3.0);\n"
  "   vec3 c=u_sunC*(sl*ph*.74)+mix(u_ambG,u_amb,h*.8+.2)*(.42+.75*h);float al=1.0-exp(-d*.042*st);float k=T*al;L+=c*k;md+=t*k;mw+=k;T*=1.0-al;}\n"
  "  else{st*=1.9;was=0.0;}\n"
  "  t+=st;}\n"
  " float A=1.0-T;if(A<.01){gl_FragColor=vec4(0.0);return;}float ds=md/max(mw,.001);vec3 c=L/A;float f=1.0-exp(-ds*u_q.x*.42-max(ds-u_fg.x,0.0)*u_fg.y*.6);A*=smoothstep(u_q.z,u_q.w,ds);\n"
  " c=mix(c,u_fogC*1.05+u_sunC*pow(max(mu,0.0),6.0)*.16,f);gl_FragColor=vec4(sqrt(clamp(c*.4,0.0,1.0))*A,A);}\n";
static const char* QVS = "attribute vec3 a_pos;uniform mat4 u_vp;void main(){gl_Position=u_vp*vec4(a_pos,1.0);}\n";
static const char* QFS = GLSL_HP "uniform sampler2D u_tex;uniform vec4 u_t;uniform mat3 u_h;void main(){vec3 q=u_h*vec3(gl_FragCoord.xy*u_t.xy*2.0-1.0,1.0);vec2 uv=q.xy/q.z*.5+.5;vec2 o=u_t.zw;vec4 c=(texture2D(u_tex,uv+o)+texture2D(u_tex,uv-o)+texture2D(u_tex,uv+vec2(o.x,-o.y))+texture2D(u_tex,uv+vec2(-o.x,o.y)))*.25;if(c.a<.004)discard;gl_FragColor=c;}\n";   // 4 taps average the dither of the small buffer away

// ---------- 2D shader (pixel coordinates), also used for the final upscale blit
static const char* UVS = "attribute vec2 a_pos;attribute vec2 a_uv;attribute vec4 a_col;uniform vec2 u_scr;varying vec2 v_uv;varying vec4 v_col;\n"
  "void main(){v_uv=a_uv;v_col=a_col;gl_Position=vec4(a_pos.x/u_scr.x*2.0-1.0,1.0-a_pos.y/u_scr.y*2.0,0.0,1.0);}\n";
static const char* UFS = "precision mediump float;uniform sampler2D u_tex;uniform float u_mode;varying vec2 v_uv;varying vec4 v_col;\n"
  "void main(){vec4 t=texture2D(u_tex,v_uv);if(u_mode<.5)gl_FragColor=v_col*t;else gl_FragColor=vec4(t.rgb,1.0);}\n";

// ---------- bloom chain: bright parts of the picture, shrunk step by step and blended back up into one wide, soft glow. All in the same sqrt encoding as the scene.
static const char* BVS = "attribute vec2 a_pos;varying vec2 v_uv;void main(){v_uv=a_pos*.5+.5;gl_Position=vec4(a_pos,0.0,1.0);}\n";
static const char* BFS = GLSL_HP "uniform sampler2D u_tex;uniform sampler2D u_t2;uniform vec4 u_t;uniform float u_mode;varying vec2 v_uv;\n"
  "vec3 bp(vec2 o){vec4 t=texture2D(u_tex,v_uv+o*u_t.xy);vec3 c=t.rgb*t.rgb*2.5;float f=1.0-smoothstep(.03,.13,t.a);float m=max(c.r,max(c.g,c.b));return c*(max(m-u_t.z*(1.0-.85*f),0.0)/(m+.6)*(1.0+u_t.w*f));}\n"   // engine fire leaves (almost) no distance in alpha: it glows at any brightness, in its own colour
  "void main(){vec2 o=u_t.xy;\n"
  " if(u_mode<.5){vec3 c=bp(vec2(-1.0,-1.0))+bp(vec2(1.0,-1.0))+bp(vec2(-1.0,1.0))+bp(vec2(1.0,1.0));gl_FragColor=vec4(sqrt(min(c*.1,1.0)),1.0);}\n"
  " else{vec3 c=(texture2D(u_tex,v_uv+o).rgb+texture2D(u_tex,v_uv-o).rgb+texture2D(u_tex,v_uv+vec2(o.x,-o.y)).rgb+texture2D(u_tex,v_uv+vec2(-o.x,o.y)).rgb)*.25;if(u_mode>1.5)c=mix(c,texture2D(u_t2,v_uv).rgb,u_t.w);gl_FragColor=vec4(c,1.0);}}\n";

// ---------- final post pass: heat haze, motion blur or edge anti-aliasing, bloom, ACES tone mapping, colour grade, vignette
static const char* FFS =
  GLSL_HP
  "uniform sampler2D u_tex;uniform sampler2D u_bl;uniform vec2 u_texel;uniform vec3 u_shT;uniform vec3 u_hiT;uniform vec4 u_g;uniform vec3 u_vg;\n"     // u_g: contrast, vibrance, bloom, exposure
  "uniform vec4 u_m0;uniform vec4 u_m1;uniform vec4 u_m2;uniform vec4 u_m3;uniform vec3 u_mb;uniform vec4 u_hz;uniform vec4 u_hp;uniform vec4 u_sw;varying vec2 v_uv;varying vec4 v_col;\n"
  "float dist(float a){return (exp2(a*8.2988)-1.0)*8.0;}\n"
  "vec3 fx(vec2 uv,vec3 rM){vec2 t=u_texel;const vec3 K=vec3(.299,.587,.114);float lM=dot(rM,K);\n"   // FXAA: blur along detected edges only
  " float lNW=dot(texture2D(u_tex,uv+vec2(-1.0,-1.0)*t).rgb,K),lNE=dot(texture2D(u_tex,uv+vec2(1.0,-1.0)*t).rgb,K),lSW=dot(texture2D(u_tex,uv+vec2(-1.0,1.0)*t).rgb,K),lSE=dot(texture2D(u_tex,uv+vec2(1.0,1.0)*t).rgb,K);\n"
  " float lmin=min(lM,min(min(lNW,lNE),min(lSW,lSE))),lmax=max(lM,max(max(lNW,lNE),max(lSW,lSE)));\n"
  " if(lmax-lmin<max(.022,lmax*.09)){float s=lM-(lNW+lNE+lSW+lSE)*.25;return clamp(rM+s*.45*smoothstep(.005,.014,abs(s)),0.0,1.0);}\n"                                             // flat areas: a touch of sharpening instead
  " vec2 dir=vec2(-((lNW+lNE)-(lSW+lSE)),(lNW+lSW)-(lNE+lSE));float dr=max((lNW+lNE+lSW+lSE)*.03125,.0078);float rc=1.0/(min(abs(dir.x),abs(dir.y))+dr);dir=clamp(dir*rc,-8.0,8.0)*t;\n"
  " vec3 a=.5*(texture2D(u_tex,uv+dir*(1.0/3.0-.5)).rgb+texture2D(u_tex,uv+dir*(2.0/3.0-.5)).rgb);\n"
  " vec3 b=a*.5+.25*(texture2D(u_tex,uv+dir*-.5).rgb+texture2D(u_tex,uv+dir*.5).rgb);float lb=dot(b,K);return (lb<lmin||lb>lmax)?a:b;}\n"
  "mediump vec3 aces(mediump vec3 v){v=vec3(dot(v,vec3(.59719,.35458,.04823)),dot(v,vec3(.07600,.90834,.01566)),dot(v,vec3(.02840,.13383,.83777)));\n"                  // ACES filmic curve (RRT + ODT fit by Stephen Hill)
  " v=(v*(v+.0245786)-.000090537)/(v*(.983729*v+.4329510)+.238081);\n"
  " return clamp(vec3(dot(v,vec3(1.60475,-.53108,-.07367)),dot(v,vec3(-.10208,1.10813,-.00605)),dot(v,vec3(-.00327,-.07276,1.07602))),0.0,1.0);}\n"
  "void main(){vec2 uv=v_uv;\n"
  " if(u_hp.x>.001){vec2 as=vec2(u_vg.y,1.0);vec2 p=(uv-u_hz.xy)*as,d=(u_hz.zw-u_hz.xy)*as;float k=clamp(dot(p,d)/max(dot(d,d),.0001),0.0,1.0);float w=mix(u_hp.y,u_hp.z,k);float m=smoothstep(w,w*.15,length(p-d*k))*smoothstep(0.0,.12,k)*(1.0-k*.7);\n"   // hot air behind the engines bends the picture
  "  if(m>.01)uv+=vec2(sin(uv.y*190.0-u_hp.w*31.0)+sin(uv.x*150.0+u_hp.w*23.0),cos(uv.x*170.0-u_hp.w*27.0)+sin(uv.y*230.0+u_hp.w*37.0))*(m*u_hp.x);}\n"
  " if(u_sw.w>.0001){vec2 p=(uv-u_sw.xy)*vec2(u_vg.y,1.0);float r=length(p),b=(r-u_sw.z)/(u_sw.z*.16+.006);uv-=p/max(r,.001)*vec2(1.0/u_vg.y,1.0)*(exp(-b*b)*u_sw.w);}\n"   // pressure wave of a big blast: a ring of dense air that bends what is behind it
  " vec3 c;vec2 vel=vec2(0.0);vec4 px=texture2D(u_tex,uv);\n"
  " if(u_mb.x>.0001){float dc=dist(px.a);if(dc>u_mb.y){vec2 q=uv*2.0-1.0;vec4 pc=u_m0+dc*(u_m1+q.x*u_m2+q.y*u_m3);if(pc.w>.1){vel=(q-pc.xy/pc.w)*.5*u_mb.x*smoothstep(u_mb.y,u_mb.y+30.0,dc);float l=length(vel);vel*=min(1.0,u_mb.z/max(l,.00001));}}}\n"   // where was this point one shutter ago?
  " if(dot(vel/u_texel,vel/u_texel)>2.2){c=px.rgb;float ws=1.0;float jt=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5;\n"
  "  for(int i=0;i<6;i++){vec2 o=uv+vel*((float(i)+.5+jt*.8)/6.0-.5);vec4 s=texture2D(u_tex,o);float w=step(u_mb.y,dist(s.a));c+=s.rgb*w;ws+=w;}c/=ws;}\n"                       // streak the background only: your plane stays sharp
  " else c=fx(uv,px.rgb);\n"
  " c*=c*2.5;vec3 b=texture2D(u_bl,uv).rgb;c+=b*b*(10.0*u_g.z*mix(.30,1.0,smoothstep(.0,.50,px.a)));c*=u_g.w;c=sqrt(aces(c));\n"   // the fire itself (alpha near 0) takes little of its own bloom: the halo stands around it and its strands stay readable
  " float l=dot(c,vec3(.299,.587,.114));float sa=max(c.r,max(c.g,c.b))-min(c.r,min(c.g,c.b));c=clamp(mix(vec3(l),c,1.0+(u_g.y-1.0)*(1.0-sa)),0.0,1.0);\n"
  " c=mix(c,c*c*(3.0-2.0*c),u_g.x);l=dot(c,vec3(.299,.587,.114));c*=mix(vec3(1.0),u_shT*1.9,.16*(1.0-smoothstep(0.0,.55,l)));c*=mix(vec3(1.0),u_hiT*1.45,.10*smoothstep(.35,1.0,l));\n"
  " vec2 q=uv-.5;c*=1.0-u_vg.x*smoothstep(.22,.95,length(q*vec2(1.0,1.15))*1.4);\n"
  " c+=(fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5)/200.0;gl_FragColor=vec4(c,1.0);}\n";

// ---------- sky of the open world: the same picture as the painted domes (gradient, thin high clouds, Milky Way, sun, stars), but the colours are uniforms, so day, dusk, night
// and weather can glide into each other. u_tex: R thickness of the high clouds, G how much light they take, B Milky Way.
static const char* OSFS = GLSL_HP "uniform sampler2D u_tex;uniform vec3 u_sunD;uniform vec3 u_sunC;uniform float u_disc;uniform float u_star;uniform vec4 u_fk;uniform vec3 u_k0;uniform vec3 u_k1;uniform vec3 u_k2;uniform vec3 u_k3;uniform vec3 u_k4;uniform vec3 u_hzc;uniform vec4 u_ci;uniform vec3 u_cl;uniform vec3 u_cd;varying vec2 v_uv;varying vec3 v_d;\n"
  "void main(){vec3 d=normalize(v_d);float v=acos(clamp(d.y,-1.0,1.0))*.3183099;vec3 c=v<.42?mix(u_k0,u_k1,v/.42):v<.5?mix(u_k1,u_k2,(v-.42)/.08):v<.54?mix(u_k2,u_k3,(v-.5)/.04):mix(u_k3,u_k4,(v-.54)/.46);\n"
  " c=mix(c,u_hzc,min(exp(-abs(d.y)*6.5)*u_ci.y,1.0));if(d.y<0.0)c=mix(c,u_hzc,clamp(.6-d.y*5.0,0.0,1.0));float s=max(dot(d,u_sunD),0.0);vec3 t=texture2D(u_tex,vec2(v_uv.x,clamp(v*2.0,.004,.996))).rgb;\n"
  " float t0=.66-u_ci.x*.30;float cov=d.y>.015?pow(smoothstep(t0,t0+.34,t.r),1.3)*smoothstep(.03,.30,d.y)*.62:0.0;c=mix(c,min(mix(u_cd,u_cl,t.g)+u_sunC*(pow(s,5.0)*.35),vec3(1.2)),cov);c+=vec3(.115,.125,.145)*(t.b*u_star*(1.0-cov)*step(0.0,d.y));\n"
  " float a=(1.0-cov*.8)*u_ci.z;c=c*c*1.32;c+=u_sunC*(pow(s,900.0)*1.6*a+pow(s,90.0)*.30*(.4+.6*a)+pow(s,10.0)*.07)+u_sunC*smoothstep(u_disc,u_disc+.00012,s)*6.0*a;\n"
  " if(u_star>.0&&d.y>.0){vec2 q=vec2(atan(d.z,d.x)+3.2,d.y)*vec2(34.0,44.0);for(int i=0;i<2;i++){vec2 ce=floor(q),f=fract(q);vec3 h3=fract(vec3(ce.xyx)*vec3(.1031,.1030,.0973));h3+=dot(h3,h3.yzx+33.33);vec2 h=fract((h3.xx+h3.yz)*h3.zy);float m=fract(h.x*17.31+h.y*5.7);vec2 e=(f-.15-.7*h)*vec2(sqrt(max(1.0-d.y*d.y,.02))*44.0/34.0,1.0);\n"
  "   c+=mix(vec3(1.0,.82,.62),vec3(.72,.86,1.0),h.y)*(exp(-dot(e,e)*(i==0?900.0:420.0))*(.10+1.9*pow(m,9.0))*step(.35,h.x)*smoothstep(.02,.22,d.y)*a*u_star*(1.0-smoothstep(u_disc-.02,u_disc,s)));q=q*2.3+7.7;}}\n"
  " if(u_fk.w>0.0)c=mix(c,u_fk.rgb+u_sunC*(s*s*s*s*s*s*.16),1.0-exp(-u_fk.w/max(d.y+.02,.02)));\n"
  " float n=fract(52.9829189*fract(dot(gl_FragCoord.xy,vec2(.06711056,.00583715))))-.5;gl_FragColor=vec4(sqrt(clamp(c*.4,0.0,1.0))+n*.7/255.0,1.0);}\n";
