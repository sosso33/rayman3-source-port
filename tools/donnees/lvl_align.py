"""Aligne Mac/PC d'une zone via les pointeurs internes (.ptr) : k-grammes uniques des (zone cible, écart) + LIS.
EN: Aligns Mac/PC of an area via the internal pointers (.ptr): unique k-grams of (target area, delta) + LIS."""
import sys, bisect
from collections import Counter
from lvl import *
K=6
def lis(pairs):
    # pairs triées par i ; LIS strict sur j
    # EN: pairs sorted by i; strict LIS on j
    tails=[];idx=[];prev=[None]*len(pairs)
    for n,(i,j) in enumerate(pairs):
        k=bisect.bisect_left(tails,j)
        if k==len(tails): tails.append(j); idx.append(n)
        else: tails[k]=j; idx[k]=n
        prev[n]=idx[k-1] if k>0 else None
    out=[];n=idx[-1] if idx else None
    while n is not None: out.append(pairs[n]); n=prev[n]
    return out[::-1]
def segments(rel):
    am,nm,im,xm,em=load(rel,True); ap,np_,ip,xp,ep=load(rel,False)
    sm=sorted(im,key=lambda t:t[1]); sp=sorted(ip,key=lambda t:t[1])
    def sig(L):
        out=[];prev=0
        for t,o in L: out.append((t,o-prev)); prev=o
        return out
    A=sig(sm);B=sig(sp)
    ga=Counter(tuple(A[i:i+K]) for i in range(len(A)-K+1)); gb=Counter(tuple(B[i:i+K]) for i in range(len(B)-K+1))
    pa={tuple(A[i:i+K]):i for i in range(len(A)-K+1) if ga[tuple(A[i:i+K])]==1}
    pairs=sorted((pa[g],j) for j in range(len(B)-K+1) for g in [tuple(B[j:j+K])] if gb[g]==1 and g in pa)
    L=lis(pairs)
    s=set()
    for i,j in L:
        for k in range(K): s.add((i+k,j+k))
    # étendre : entre ancres, appariement séquentiel quand les écarts coïncident
    # EN: extend: between anchors, sequential matching when the deltas coincide
    anchors=sorted(s)
    return am,ap,em,ep,[(sm[i][1],sp[j][1]) for i,j in anchors],(A,B,anchors)
if __name__=='__main__':
    rel=sys.argv[1]
    am,ap,em,ep,anchors,_=segments(rel)
    prev=None
    print(len(am),len(ap),'diff',len(am)-len(ap),'ancres',len(anchors))
    for i,(x,y) in enumerate(anchors):
        d=x-y
        if d!=prev: print(f"  ancre#{i} mac {x:#x} pc {y:#x} delta {d:+d}"); prev=d
