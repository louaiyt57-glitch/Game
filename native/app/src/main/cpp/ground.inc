// ---- ground.inc: the shader that paints the land, and which version of it each piece of land needs. Included from gfx.inc.
// The land fills most of the screen, so this is where the frame time goes. Three things keep it cheap without changing the picture:
//   1. what does not change is not computed again: the shadows that hills, trees, rocks and buildings throw on the ground are baked into a map seen from above
//      (shadowPass in play.inc) and read with one texture look-up; haze, snow and base colour are worked out per vertex;
//   2. every block of land is drawn with the smallest version that covers it (enum below), so nobody pays for runway markings, wet shores or engine light far from them;
//   3. colour and light run in half precision, which phone GPUs do at twice the speed. Positions stay in full precision.
// Included text of both shaders: NEAR = close-up detail (within 420 m), WET = shores and shallows, BED = deep lake beds, LIT = engine and blast light plus live shadows of moving things, ROAD = gravel roads, BASE = the airbase.
static const char* GVS =
  "attribute vec3 a_pos;attribute vec3 a_nrm;attribute vec2 a_uv;attribute vec4 a_col;\n"
  "uniform mat4 u_vp;uniform mat4 u_model;uniform vec3 u_cam;uniform vec3 u_camF;uniform mediump vec3 u_sunD;uniform mediump vec3 u_sunC;uniform mediump vec3 u_hemiS;uniform vec3 u_fogC;uniform float u_fogD;uniform vec2 u_fg;uniform vec4 u_wxp;uniform vec4 u_lm;uniform vec4 u_mor;\n"
  "varying vec3 v_pos;varying mediump vec4 v_nrm;varying mediump vec4 v_col;varying mediump vec4 v_fog;varying mediump vec4 v_rv;varying vec4 v_uv;\n"
  "#ifdef BAKE\n"
  "uniform mat4 u_shVP;varying vec3 v_sh;\n"
  "#endif\n"
  "void main(){vec3 ap=a_pos,an=a_nrm;vec4 ac=a_col;\n"
  " if(u_mor.w>0.0){vec2 dd=abs(a_pos.xz-u_mor.xy);float k=clamp((max(dd.x,dd.y)-u_mor.z)/(u_mor.w-u_mor.z),0.0,1.0);float q=a_uv.y;float rk=floor(q/262144.0);q-=rk*262144.0;float qz=floor(q/512.0);vec2 cn=vec2(q-qz*512.0,qz)/255.5-1.0;\n"   // a terrain ring hands over to the coarser one: shape, normal, colour and rockiness glide together (packing: terrainVerts)
  "  float c=a_nrm.y;float cr=floor(c/65536.0);c-=cr*65536.0;float cg=floor(c/256.0);vec2 n=mix(a_nrm.xz,cn,k);an=vec3(n.x,sqrt(max(1.0-dot(n,n),0.0)),n.y);ac=mix(a_col,vec4(vec3(cr,cg,c-cg*256.0)/255.0,rk/63.0),k);ap.y=mix(a_pos.y,a_uv.x,k);}\n"
  " vec3 w=(u_model*vec4(ap,1.0)).xyz;an=mat3(u_model)*an;\n"
  "#ifdef BAKE\n"
  " v_sh=(u_shVP*vec4(w+normalize(an)*.9,1.0)).xyz*.5+.5;gl_Position=vec4((w.xz-u_lm.xy)*u_lm.z*2.0,0.0,1.0);}\n"
  "#else\n"
  " gl_Position=u_vp*vec4(w,1.0);v_pos=w;vec3 rv=w-u_cam;float dist=length(rv);v_rv=vec4(rv*.015625,dot(rv,u_camF)*.125);\n"
  " vec3 so=ac.rgb*ac.rgb;v_nrm=vec4(an,smoothstep(.30,.62,min(so.r,so.b)));v_col=vec4(mix(vec3(dot(so,vec3(.3,.6,.1))),so,.86),ac.a);\n"
  " v_uv=vec4((w.xz-u_lm.xy)*u_lm.z+.5,(w.xz+u_sunD.xz*(max(u_wxp.z-w.y,0.0)/max(u_sunD.y,.3))+u_wxp.xy)/4096.0);\n"
  " float hy=max(.5*(w.y+u_cam.y),0.0),f=1.0-exp(-dist*u_fogD*(.45+.75*exp(-hy*.010))-max(dist-u_fg.x,0.0)*u_fg.y*exp(-hy*.0022));float sg=max(dot(rv,u_sunD)/max(dist,.01),0.0);sg*=sg*sg;\n"   // aerial perspective, as in put() of the other world shaders
  " v_fog=vec4(mix(u_hemiS*.55+u_fogC*.25,u_fogC,f)+u_sunC*(sg*sg)*.16,f);}\n"
  "#endif\n";
static const char* GFS =
  "#ifdef GL_FRAGMENT_PRECISION_HIGH\n#define HP highp\n#else\n#define HP mediump\n#endif\nprecision mediump float;\n"
  "uniform HP vec3 u_tint;uniform vec3 u_hemiS;uniform vec3 u_hemiG;uniform vec3 u_sunC;uniform vec3 u_sunD;uniform HP vec4 u_shi;uniform HP vec4 u_wxp;\n"
  "uniform sampler2D u_det;uniform sampler2D u_detN;uniform sampler2D u_wx;uniform sampler2D u_lmap;\n"
  "varying HP vec3 v_pos;varying vec4 v_nrm;varying vec4 v_col;varying vec4 v_fog;varying vec4 v_rv;varying HP vec4 v_uv;\n"
  "#if defined(LIT) || defined(BAKE)\n"
  "HP float upk(HP vec4 c){return dot(c,vec4(1.0,1.0/255.0,1.0/65025.0,1.0/16581375.0));}\n"
  "float pcf(HP sampler2D s,HP vec3 sc,HP float N,HP float bias){HP vec2 p=sc.xy*N-.5;vec2 f=fract(p);HP vec2 b=(floor(p)+.5)/N;HP float t=1.0/N;HP float z=min(sc.z,.9999)-bias;\n"
  " float a=step(z,upk(texture2D(s,b))),c=step(z,upk(texture2D(s,b+vec2(t,0.0)))),d=step(z,upk(texture2D(s,b+vec2(0.0,t)))),e=step(z,upk(texture2D(s,b+vec2(t,t))));f=f*f*(3.0-2.0*f);return mix(mix(a,c,f.x),mix(d,e,f.x),f.y);}\n"
  "#endif\n"
  "#ifdef BAKE\n"
  "uniform HP sampler2D u_sh;varying HP vec3 v_sh;uniform vec2 u_bk;\n"                                          // seen from above: how much sun reaches the ground at each spot. Fades to full sun toward the edge of the map
  "void main(){HP vec2 e=min(gl_FragCoord.xy,vec2(u_bk.x)-gl_FragCoord.xy)*u_bk.y;float ed=smoothstep(.01,.08,min(e.x,e.y));HP vec2 o=min(v_sh.xy,1.0-v_sh.xy);float s=min(o.x,o.y)>0.002?pcf(u_sh,v_sh,u_shi.x,.0005):1.0;gl_FragColor=vec4(vec3(mix(1.0,s,ed)),1.0);}\n"
  "#else\n"
  "#ifdef LIT\n"
  "uniform HP vec4 u_pl0;uniform vec3 u_plc0;uniform HP vec4 u_pl1;uniform vec3 u_plc1;uniform HP sampler2D u_ssh;uniform HP mat4 u_ssVP;uniform HP sampler2D u_dsh;uniform HP mat4 u_dsVP;uniform float u_dsN;\n"
  "#endif\n"
  "#ifdef WET\n"
  "uniform HP float u_time;\n"
  "#endif\n"
  "#if defined(ROAD) || defined(BASE)\n"
  "uniform sampler2D u_road;uniform HP vec2 u_rdo;uniform HP vec4 u_rwp;uniform HP vec4 u_rws;\n"
  "HP float bx1(HP float x,HP float a,HP float w){return 1.0-smoothstep(a-w,a+w,abs(x));}\n"
  "#endif\n"
  "float p8(float x){x*=x;x*=x;return x*x;}\n"
  "#ifdef OPEN\n"   // open world: rock takes its colour from a map of the lands around you (openenv.inc), and rain wets the ground
  "uniform sampler2D u_bio;uniform HP vec3 u_bic;uniform float u_bw;\n"
  "vec3 bioR(HP vec2 g){HP vec2 q=clamp((g-u_bic.xy)*u_bic.z,.004,.996);return texture2D(u_bio,vec2(q.x,q.y*.5)).rgb;}\n"
  "#define ROCKC bioR(g)\n"
  "#else\n"
  "#define ROCKC u_tint\n"
  "#endif\n"
  "void put(vec3 col){gl_FragColor=vec4(sqrt(clamp(mix(col,v_fog.rgb,v_fog.a)*.4,0.0,1.0)),clamp(log2(1.0+max(v_rv.w,0.0))*.1205,0.0,.996));}\n"
  "void main(){float rl=length(v_rv.xyz),dist=rl*64.0;vec3 vd=v_rv.xyz/rl;vec3 n=normalize(v_nrm.xyz);HP vec2 g=v_pos.xz;\n"
  "#ifdef BED\n"
  " {vec3 b=v_col.rgb;float e=texture2D(u_det,g*.0191+vec2(.37,.11)).r;b*=(.33+.36*texture2D(u_det,g*.0023).b)*(.5+e);float dl=max(dot(n,u_sunD),0.0);vec3 h=normalize(u_sunD-vd);\n"
  "  put(b*(u_sunC*dl*.92+mix(u_hemiG,u_hemiS,n.y*.5+.5)*.82)+u_sunC*(p8(max(dot(n,h),0.0))*p8(max(dot(n,h),0.0))*dl*(.10+.52*e*e)));}}\n"   // bed under 15 m of water or more, which hides all but its tone and shine
  "#else\n"
  " vec4 dB=texture2D(u_det,g*.0191+vec2(.37,.11));float m1=texture2D(u_det,g*.0023).b,m2=texture2D(u_det,g*.0071+vec2(.21,.63)).b;\n"
  "#ifdef NEAR\n"
  " float mid=1.0-smoothstep(500.0,2200.0,dist),nr=1.0-smoothstep(60.0,420.0,dist),fr=smoothstep(140.0,700.0,dist);vec4 dA=texture2D(u_det,g*.083);vec2 nA=texture2D(u_detN,g*.083).xy*2.0-1.0;float gr=mix(dB.r,dA.r,.6*nr);\n"
  " vec2 nB=texture2D(u_detN,g*.0191+vec2(.37,.11)).xy*2.0-1.0;vec2 gn=nA*(nr*.85)+nB*(.75*mid);if(fr>.01)gn+=(texture2D(u_detN,g*.0037+.6).xy*2.0-1.0)*(.55*fr);\n"
  "#else\n"
  " float mid=1.0-smoothstep(500.0,2200.0,dist),fr=smoothstep(140.0,700.0,dist);float gr=dB.r;vec2 gn=(texture2D(u_detN,g*.0037+.6).xy*2.0-1.0)*(.55*fr);if(mid>.0)gn+=(texture2D(u_detN,g*.0191+vec2(.37,.11)).xy*2.0-1.0)*(.75*mid);\n"
  "#endif\n"
  " float rw=v_col.a,rh=dB.g,rk=0.0,sw=v_nrm.w;vec3 rn=vec3(0.0),rock=vec3(0.0);\n"
  " if(rw>.04){vec2 an=abs(n.xz);float sx=step(.5,an.x/(an.x+an.y+.001)+(m2-.5)*.25);HP vec2 q=mix(v_pos.xy,v_pos.zy,sx);q.x+=m1*22.0;float r1=texture2D(u_det,q*.021).g,r3=texture2D(u_det,q.yx*vec2(.0083,.0061)+.17).g;vec2 q1=texture2D(u_detN,q*.021).zw*2.0-1.0,q3=texture2D(u_detN,q*.0063+.4).zw*2.0-1.0;\n"   // cliffs: rock projected from the side, so it never smears; three scales, the biggest takes over far away so no pattern repeats
  "#ifdef NEAR\n"
  "  rh=mix(r1*.62+texture2D(u_det,q*.093+.31).g*.38*nr+.19*(1.0-nr),r3,.35+.45*fr);\n"
  "#else\n"
  "  rh=mix(r1*.62+.19,r3,.35+.45*fr);\n"
  "#endif\n"
  "  vec2 k=q1*(1.0-.6*fr)+q3*(.5+.9*fr);rn=vec3(k.x*(1.0-sx),k.y,k.x*sx);rk=smoothstep(.32,.62,rw+(rh-.5)*.7);\n"
  "  rock=ROCKC;rock*=rock*((.42+1.05*rh)*(.72+.56*texture2D(u_det,vec2(v_pos.y*.0125+m1*.35,m2*.12)).b));}\n"
  " vec3 soil=v_col.rgb*mix(mix(vec3(1.2,1.03,.72),vec3(.82,.98,.92),smoothstep(.3,.7,m2))*(.66+.72*m1),vec3(.94+.12*m1),sw);soil*=1.0+((gr-.5)+(dB.b-.5)*.35)*(mid*(1.0-.78*sw));\n"
  " vec3 alb=mix(soil,rock,rk);\n"
  "#ifdef ROAD\n"
  " HP float rd=texture2D(u_road,(g-u_rdo)/1400.0).r*14.0;if(rd<9.0){HP float e=rd+(gr-.5)*2.2;float ro=(1.0-smoothstep(3.1,4.3,e))*(1.0-smoothstep(.55,.95,rw));float tr=bx1(rd-1.55,.45,.35);vec3 grv=mix(vec3(.20,.17,.13),vec3(.30,.27,.22),dA.b)*(.8+.4*m2);grv=mix(grv,grv*.66,tr);grv=mix(grv,soil*.8,.45*(1.0-smoothstep(.1,.7,rd))*step(.45,gr));\n"      // gravel road: two worn wheel tracks, grass between, ragged edges
  "  alb=mix(alb,grv,ro);alb*=1.0-.25*bx1(rd-4.8,.6,.9)*(1.0-ro);rk*=1.0-ro;gn*=1.0-.55*ro;}\n"
  "#endif\n"
  "#ifdef BASE\n"
  " float lamp=0.0;\n"
  " HP vec2 pl=g-u_rwp.xy;HP float ru=dot(pl,u_rwp.zw),rv2=dot(pl,vec2(u_rwp.w,-u_rwp.z))*u_rws.w;if(abs(ru)<u_rws.x+30.0&&rv2>-40.0&&rv2<u_rws.z+20.0){HP float af=max(dist*.0016,.04);\n"      // airbase: runway, taxiways, apron
  "  float rwy=bx1(ru,u_rws.x,af)*bx1(rv2,u_rws.y,af);float tx=max(max(bx1(ru+u_rws.x-12.0,6.0,af),bx1(ru-u_rws.x+12.0,6.0,af)),bx1(ru+20.0,6.0,af))*step(0.0,rv2)*bx1(rv2-22.0,24.0,af);tx=max(tx,bx1(rv2-40.0,6.5,af)*bx1(ru,u_rws.x-6.0,af));float ap=bx1(ru,u_rws.x-14.0,af)*bx1(rv2-74.0,30.0,af);float pv=max(rwy,max(tx,ap));\n"
  "  HP vec2 sl=abs(fract(vec2(ru,rv2)/vec2(9.0,8.5))-.5);float jn=max(smoothstep(.488,.497,sl.x),smoothstep(.487,.497,sl.y))*nr;vec3 asp=vec3(.052,.054,.058)*(.72+.6*dB.b)*(.85+.3*dA.g),con=vec3(.27,.262,.245)*(.74+.52*dB.b)*(.9+.2*m2)*(1.0-.5*jn);\n"
  "  vec3 pc=mix(con,asp,max(rwy,tx*.85));float sk=rwy*bx1(rv2,5.0,4.5)*smoothstep(u_rws.x-20.0,u_rws.x-70.0,abs(ru))*smoothstep(u_rws.x-150.0,u_rws.x-90.0,abs(ru));pc*=1.0-.45*sk*(.5+gr);\n"           // tyre marks where they touch down
  "  float ln=rwy*bx1(rv2,.42,af)*step(fract(ru/22.0),.55)*step(abs(ru),u_rws.x-34.0);ln=max(ln,rwy*bx1(abs(rv2)-u_rws.y+1.3,.35,af));HP float en=u_rws.x-abs(ru);ln=max(ln,rwy*step(5.0,en)*step(en,24.0)*bx1(fract(rv2/3.0)-.5,.28,af*.3)*step(abs(rv2),u_rws.y-2.0));ln=max(ln,rwy*bx1(en-52.0,8.0,af)*bx1(abs(rv2)-5.0,1.4,af));\n"
  "  float yl=max(bx1(rv2-40.0,.18,af)*bx1(ru,u_rws.x-12.0,af),bx1(ru+20.0,.18,af)*bx1(rv2-22.0,18.0,af));yl=max(yl,ap*bx1(rv2-47.0,.12,af));float wr=.55+.45*smoothstep(.3,.6,dA.r*.5+dB.r*.5);pc=mix(pc,vec3(.62),ln*wr);pc=mix(pc,vec3(.55,.36,.05),yl*wr);\n"
  "  float ls=bx1(fract(ru/24.0)-.5,.02+.0006*dist*.04,.012)*bx1(abs(rv2)-u_rws.y-1.2,.45,.3)*step(abs(ru),u_rws.x+1.0);lamp=ls;float ed=smoothstep(0.0,1.0,pv);alb=mix(alb*(1.0-.28*max(bx1(ru,u_rws.x+6.0,6.0)*bx1(rv2,u_rws.y+4.0,4.0),0.0)),pc,ed);rk*=1.0-ed;gn*=1.0-.88*ed;}\n"
  "#endif\n"
  " n=normalize(n+mix(vec3(gn.x,0.0,gn.y),rn*(1.25*max(mid,.55*fr)),rk));float ndl=max(dot(n,u_sunD),0.0);float sv=texture2D(u_lmap,v_uv.xy).g;\n"
  "#ifdef LIT\n"
  " if(ndl>.002){HP vec3 s1=(u_dsVP*vec4(v_pos+normalize(v_nrm.xyz)*.9,1.0)).xyz*.5+.5;if(u_dsN>1.0&&s1.x>.01&&s1.x<.99&&s1.y>.01&&s1.y<.99&&s1.z>0.0&&s1.z<1.0)sv=min(sv,pcf(u_dsh,s1,u_dsN,.0005));\n"                       // moving things: enemies, wreckage
  "  if(u_shi.y>.01){HP vec3 s2=(u_ssVP*vec4(v_pos+normalize(v_nrm.xyz)*.12,1.0)).xyz*.5+.5;if(s2.x>.01&&s2.x<.99&&s2.y>.01&&s2.y<.99&&s2.z>0.0)sv=min(sv,mix(1.0,pcf(u_ssh,s2,512.0,.002),s2.z>1.0?u_shi.y:1.0));}}\n"   // your own plane
  "#endif\n"
  " sv*=1.0-u_wxp.w*texture2D(u_wx,v_uv.zw).g;vec3 l=u_sunC*(ndl*sv)+mix(u_hemiG,u_hemiS,n.y*.5+.5)*mix(1.0,.45+.75*mix(gr,rh,rk),mid*.8);\n"
  "#ifdef LIT\n"
  " if(u_plc0.r>.0005){HP vec3 d0=u_pl0.xyz-v_pos;HP float l0=length(d0);float a0=clamp(1.0-l0/u_pl0.w,0.0,1.0);l+=u_plc0*(a0*a0*a0*(max(dot(n,vec3(d0/l0)),0.0)*.85+.15));}HP vec3 d1=u_pl1.xyz-v_pos;HP float l1=length(d1);float a1=clamp(1.0-l1/u_pl1.w,0.0,1.0);\n"
  " l+=u_plc1*(mix(1.0,.45,1.0-smoothstep(.25,.32,u_hemiS.g))*a1*a1*a1*max(dot(n,vec3(d1/l1))*.68+.32,0.0));\n"      // the engine fire: a long source, so it wraps round what it lights
  "#endif\n"
  " float sp=rk*.05+sw*.25;\n"
  "#ifdef OPEN\n"
  " float wr0=u_bw*(1.0-.55*smoothstep(.0,.55,1.0-n.y)),wq=wr0*(.55+.45*smoothstep(.42,.60,m2));alb*=1.0-.40*wr0;sp+=wq*.5;\n"   // rain darkens the ground and leaves a shine in the hollows
  "#else\n"
  " const float wq=0.0;\n"
  "#endif\n"
  "#ifdef WET\n"
  " float wl=v_pos.y-u_shi.w;float wet=1.0-smoothstep(.2,3.2,wl+(m2-.5)*1.5);alb*=1.0-.5*wet;sp+=wet*.5*(1.0-wq);\n"                    // wet shoreline
  "#ifdef NEAR\n"
  " if(wl<0.0){float c1=texture2D(u_det,g*.045+vec2(u_time*.018,u_time*.011)).b,c2=texture2D(u_det,g*.052-vec2(u_time*.014,u_time*.02)).b;c1=1.0-abs(c1-c2);c1*=c1;l+=u_sunC*(c1*c1*c1*c1*c1*c1*c1*.7*smoothstep(-14.0,-.5,wl)*sv);}\n"   // sunlight dancing on the lake bed
  "#endif\n"
  "#endif\n"
  " float hh=p8(max(dot(n,normalize(u_sunD-vd)),0.0));float h2=hh*hh;vec3 col=alb*l+u_sunC*(h2*h2*hh*ndl*sv*sp);\n"
  "#ifdef BASE\n"
  " col+=lamp*vec3(1.6,1.45,1.0);\n"
  "#endif\n"
  " put(col);}\n"
  "#endif\n"
  "#endif\n";
