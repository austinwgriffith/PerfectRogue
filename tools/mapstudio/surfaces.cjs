module.exports=(insert,replace)=>{
 // Older game builds estimate setup conversion space from input length only.
 insert('ok = spawns > 0 && !f.err && rzipStored(&f, out);','if(f.n<256)bufZeros(&f,256-f.n);')
 replace('lglLadder(lg, &lg->ladders[i], &lists[8])','lglLadder(lg, &lg->ladders[i], &lists[LGSURF_WALL])')
 replace('#define LGL_LISTS 10','#define LGL_LISTS (10+PAINT_MAX)')
 replace('lglWallQuad(lists, &T, c, sa, nrm);','if(!paintedWall(ai,lists,c,sa,nrm))lglWallQuad(lists, &T, c, sa, nrm);')
 for(const [k,surf,n] of [[0,'FLOOR','up'],[1,'CEIL','down']]){
  const call='lglQuad(&lists[LGSURF_'+surf+'], c, sa, ta, T.uv[LGSURF_'+surf+'], '+n+');'
  replace(call,'if(!painted(ai,'+k+',lists,c,sa,ta,'+n+'))'+call)
 }
 replace('for (k = 6; k < 10; k++)','for (k = 6; k < LGL_LISTS; k++)')
 replace('bufU32(&gdl, T.word[LGSURF_WALL]); bufU32(&gdl, (k < 8 ?', 'if(k>=10)lc.ao=1; bufU32(&gdl,k>=10?0xc0080002u:T.word[LGSURF_WALL]); bufU32(&gdl, (k>=10 ? LGTEX_FIRST-1+studio[ai].paint[k-10].id : k < 8 ?')
 replace('uint16_t listed[5 * LGL_NUMTHEMES + 4]','uint16_t listed[4096]')
 replace('const uint16_t tn = k < 3 ? T.tex[k]', 'const uint16_t tn = k >= 8 ? (studio[r].paint[k-8].id ? LGTEX_FIRST-1+studio[r].paint[k-8].id : 0) : k < 3 ? T.tex[k]')
 replace('for (k = 0; k < 8; k++) {\n\t\t\t\t\tconst uint16_t tn','for (k = 0; k < 8+PAINT_MAX; k++) {\n\t\t\t\t\tconst uint16_t tn')
 replace('CHK(rtex[m] == T.tex[0]','CHK(paintedTexture(r-1,rtex[m]) || rtex[m] == T.tex[0]')
 replace('q < rn && rtex[q] != (lglIsGrating','q < rn && rtex[q] != LGTEX_FIRST-1+studio[r-1].paint[0].id && rtex[q] != (lglIsGrating')
 replace('uint32_t texs[64];','uint32_t texs[512];')
 replace('CHK(ntex < 64, "bg: more than 64 different textures")','CHK(ntex < 512, "bg: more than 512 different textures")')
 // Per-fixture falloff and color, baked into native vertex colors.
 insert('if (f > ill) {', 'if(lc->lg && i<studio[lc->ai].numLights){const int *l=studio[lc->ai].light[i]; if(l[4]){int64_t rr=l[4]*l[4];f=1000*rr/(rr+dx*dx+dy*dy+dz*dz);} f=f*l[3]/100;}')
 replace('int64_t ill = 0, scale;', 'int64_t ill = 0, scale, colored[3]={0},sum=0;')
 insert('if (f > ill) {','if(lc->lg && i<studio[lc->ai].numLights){sum+=f*f;for(int h=0;h<3;h++)colored[h]+=f*f*studio[lc->ai].light[i][h];}')
 insert('if (v > 255) v = 255;   /* (grime','if(sum)v=v*colored[c]/(255*sum);')
}
