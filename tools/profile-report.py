import sys,subprocess,collections,re,os
D={'asteroid-maps.so':'build/dbg/usr/lib/.debug/asteroid-maps.so','libc.so.6':'build/dbgsys/usr/lib/.debug/libc.so.6','libfreetype.so.6':'build/dbgsys/usr/lib/.debug/libfreetype.so.6.20.6','libharfbuzz.so.0':'build/dbgsys/usr/lib/.debug/libharfbuzz.so.0.61232.0'}
L=open(sys.argv[1]).read().split('\n'); base=int(L[0].split()[1],16); S=[l.split(' ') for l in L[1:] if l]
def parse(f,first):
    if '!' in f:
        l,r=f.rsplit('!',1); s,o=r.rsplit('+',1); return os.path.basename(l),int(o,16)-(0 if first else 2),s
    a=int(f,16)
    if base<=a<base+0x2000000: return 'asteroid-maps.so',(a&~1)-base-(0 if first else 2),None
    return 'hybris/mali',a,None
need=collections.defaultdict(set); P=[]
for s in S:
    fr=[parse(x,i==0) for i,x in enumerate(s[1:])]
    P.append((s[0],fr))
    for l,o,_ in fr: need[l].add(o)
N={}
for l,off in need.items():
    if l not in D: continue
    off=sorted(o for o in off if o>=0); out=subprocess.run(['addr2line','-aCfi','-e',D[l]],input='\n'.join(map(hex,off)),capture_output=True,text=True).stdout.split('\n')
    cur=None
    for x in out:
        if re.match(r'^0x[0-9a-f]+$',x): cur=int(x,16); N[l,cur]=[]; k=0
        elif cur is not None and x:
            if k%2==0: N[l,cur].append(re.sub(r'<.*','<>',re.sub(r'\(.*','',x.replace('(anonymous namespace)::','').replace('operator()','op()')))[:80])
            k+=1
def names(f):
    l,o,s=f
    r=N.get((l,o))
    if r and r[0]!='??': return r if l=='asteroid-maps.so' else [l+'!'+r[-1]]
    return [l+'!'+(s or '?')]
outer=collections.Counter(); cum=collections.Counter(); th=collections.Counter()
sel=sys.argv[4] if len(sys.argv)>4 else None; n=0
for t,fr in P:
    al=[names(f) for f in fr]; allnames=set(x for a in al for x in a)
    if sel and not any(sel in x for x in allnames): continue
    n+=1; th[t]+=1; outer[al[0][-1]]+=1
    for x in allnames: cum[x]+=1
print(n,'of',len(S),'samples; threads',th.most_common(9))
a=int(sys.argv[2]); b=int(sys.argv[3])
print('--- self'); [print('%5.1f%% %s'%(100*c/n,k)) for k,c in outer.most_common(a)]
print('--- cumulative'); [print('%5.1f%% %s'%(100*c/n,k)) for k,c in cum.most_common(b) if 'std::' not in k and 'restorer' not in k]
