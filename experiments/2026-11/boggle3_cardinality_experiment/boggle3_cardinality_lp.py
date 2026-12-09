#!/usr/bin/env python3
"""3x3 Boggle: valid vowel-cut inequalities added to pair-marginal
and optional shared-center wedge LP. Fixed multiset `adeelprst`.

Compares root LP objective under combinations of triangle inequalities and
exact cardinality-constrained maximum-cut inequality (3 vowels on 3x3 grid).
Only valid necessary inequalities are added; no heuristic restrictions.
"""
from __future__ import annotations
import argparse
from collections import Counter
from pathlib import Path
from itertools import combinations
from time import perf_counter
import numpy as np
from scipy.optimize import linprog
from scipy.sparse import coo_matrix

N=9
TARGET=Counter('adeelprst')
LETTERS='adelprst'
VOWELS={'a','e','i','o','u'}
WORDS=Path(__file__).with_name('boggle3_words.txt').read_text().split()
SCORE=lambda n: 1 if n<=4 else 2 if n==5 else 3 if n==6 else 5 if n==7 else 11
EDGES=list((u,v) for u in range(N) for v in range(u+1,N)
           if abs(u//3-v//3)<=1 and abs(u%3-v%3)<=1)
NEIGH={u:[v for v in range(N) if u!=v and abs(u//3-v//3)<=1 and abs(u%3-v%3)<=1] for u in range(N)}
TRIANGLES=[T for T in combinations(range(N),3) if all(tuple(sorted((u,v))) in EDGES for u,v in combinations(T,2))]

class LP:
 def __init__(self):
  self.c=[];self.lb=[];self.ub=[];self.E=[];self.erhs=[];self.U=[];self.urhs=[]
 def var(self,c=0.,ub=1.):
  k=len(self.c);self.c.append(c);self.lb.append(0);self.ub.append(ub);return k
 def eq(self,row,rhs=0.):self.E.append(row);self.erhs.append(rhs)
 def ubrow(self,row,rhs=0.):self.U.append(row);self.urhs.append(rhs)
 def mat(self,rows):
  ii=[];jj=[];vv=[]
  for i,row in enumerate(rows):
   for j,v in row.items():
    if v:ii.append(i);jj.append(j);vv.append(v)
  return coo_matrix((vv,(ii,jj)),shape=(len(rows),len(self.c))).tocsr()
 def solve(self,timelimit=60):
  print('model',len(self.c),'variables',len(self.E),'equalities',len(self.U),'inequalities',flush=True)
  st=perf_counter()
  res=linprog(self.c,A_ub=self.mat(self.U),b_ub=self.urhs,A_eq=self.mat(self.E),b_eq=self.erhs,
     bounds=list(zip(self.lb,self.ub)),method='highs-ipm',options={'time_limit':timelimit})
  print('solve',res.message,'bound',-res.fun if res.fun is not None else None,'time',round(perf_counter()-st,3),flush=True)
  return res

def build(wedges=False, triangles=False, global_cut=False, case=None, vowel_global=False, lifted_counts=False, global_edge_supply=False, all_pair_counts=False):
 b=LP()
 x={(i,a):b.var() for i in range(N) for a in LETTERS}
 z={w:b.var(c=-SCORE(len(w))) for w in WORDS}
 for i in range(N):b.eq({x[i,a]:1 for a in LETTERS},1)
 for a in LETTERS:b.eq({x[i,a]:1 for i in range(N)},TARGET[a])
 t={}
 for u,v in combinations(range(N),2):
  for a in LETTERS:
   for aa in LETTERS:
    if a==aa and TARGET[a]==1:continue
    t[(u,v),a,aa]=b.var()
  for a in LETTERS:
   row={t[(u,v),a,aa]:1 for aa in LETTERS if ((u,v),a,aa) in t}
   row[x[u,a]]=-1;b.eq(row)
  for aa in LETTERS:
   row={t[(u,v),a,aa]:1 for a in LETTERS if ((u,v),a,aa) in t}
   row[x[v,aa]]=-1;b.eq(row)
 def pairvar(u,v,a,aa):
  if u<v:return t.get(((u,v),a,aa))
  return t.get(((v,u),aa,a))
 # Exact-multiset conditional-count identity: conditioned on X_i=a,
 # the other eight squares contain precisely TARGET[bb]-[a=bb] copies of bb.
 if lifted_counts:
  for i in range(N):
   for a in LETTERS:
    for bb in LETTERS:
     row={x[i,a]:-(TARGET[bb]-(a==bb))}
     for j in range(N):
      if j==i:continue
      t_j=pairvar(i,j,a,bb)
      if t_j is not None:row[t_j]=row.get(t_j,0)+1
     b.eq(row)
 # There are exactly TARGET[a]*TARGET[bb] unordered tile pairs with
 # distinct labels a != bb, and C(TARGET[a],2) with identical labels.
 if all_pair_counts:
  for ia,a in enumerate(LETTERS):
   for bb in LETTERS[ia:]:
    row={}
    for i,j in combinations(range(N),2):
     for aa,cc in ((a,bb),) if a==bb else ((a,bb),(bb,a)):
      v=t.get(((i,j),aa,cc))
      if v is not None:row[v]=1
    exact=(TARGET[a]*(TARGET[a]-1)//2) if a==bb else TARGET[a]*TARGET[bb]
    b.eq(row, exact)
 # Necessary directed bigram counts
 for w in WORDS:
  for (a,aa),m in Counter(w[j:j+2] for j in range(len(w)-1)).items():
   row={z[w]:m}
   for u in range(N):
    for v in NEIGH[u]:
     j=pairvar(u,v,a,aa)
     if j is not None:row[j]=row.get(j,0)-1
   b.ubrow(row)
 # Necessary undirected distinct-edge counts
 edge_types=sorted(set(tuple(sorted(w[j:j+2])) for w in WORDS for j in range(len(w)-1)))
 edge_expr={}
 for a,c in edge_types:
  expr={}
  for u,v in EDGES:
   for aa,cc in ([(a,c)] if a==c else [(a,c),(c,a)]):
    j=pairvar(u,v,aa,cc)
    if j is not None:expr[j]=expr.get(j,0)+1
  edge_expr[a,c]=expr
 # Any adjacency of type {a,c} consumes a distinct unordered tile pair.
 if global_edge_supply:
  for (a,c),expr in edge_expr.items():
   supply=(TARGET[a]*(TARGET[a]-1)//2) if a==c else TARGET[a]*TARGET[c]
   b.ubrow(expr,supply)
 for w in WORDS:
  for key,m in Counter(tuple(sorted(w[j:j+2])) for j in range(len(w)-1)).items():
   row={z[w]:m}
   for j,coef in edge_expr[key].items():row[j]=row.get(j,0)-coef
   b.ubrow(row)
 # Vowel/nonvowel indicator for each physical edge, represented by pair marginals.
 B={}
 for u,v in EDGES:
  q={}
  for a in LETTERS:
   for aa in LETTERS:
    if (a in VOWELS)!=(aa in VOWELS):
     j=pairvar(u,v,a,aa)
     if j is not None:q[j]=1
  B[(u,v)]=q
 def sum_expr(EE):
  row={}
  for edge in EE:
   for j,c in B[edge].items():row[j]=row.get(j,0)+c
  return row
 if triangles:
  for T in TRIANGLES:
   b.ubrow(sum_expr(combinations(T,2)),2)
 total=sum_expr(EDGES)
 # Enumeration of all binary vowel patterns with the same number of vowels:
 num_vowels=sum(TARGET[a] for a in LETTERS if a in VOWELS)
 histogram=Counter(sum(((u in S)!=(v in S)) for u,v in EDGES) for S in map(set,combinations(range(N),num_vowels)))
 maxcut=max(histogram)
 if global_cut:b.ubrow(total,maxcut)
 if case=='nonmax':b.ubrow(total,maxcut-1)
 elif case=='max':
  b.ubrow({j:-c for j,c in total.items()},-maxcut)
 if vowel_global:
  placements=[S for S in map(frozenset,combinations(range(N),num_vowels))
              if (case is None or (sum((u in S)!=(v in S) for u,v in EDGES)==maxcut)==(case=='max'))]
  lam={S:b.var() for S in placements}
  b.eq({j:1 for j in lam.values()},1)
  for u in range(N):
   row={x[u,a]:1 for a in LETTERS if a in VOWELS}
   for S,j in lam.items():
    if u in S:row[j]=row.get(j,0)-1
   b.eq(row)
  for u,v in combinations(range(N),2):
   row={t[(u,v),a,aa]:1 for a in LETTERS for aa in LETTERS
        if a in VOWELS and aa in VOWELS and ((u,v),a,aa) in t}
   for S,j in lam.items():
    if u in S and v in S:row[j]=row.get(j,0)-1
   b.eq(row)
  print('vowel placement distributions',len(lam),flush=True)
 if wedges:
  patterns=sorted(set(min(w[j:j+3],w[j:j+3][::-1]) for w in WORDS for j in range(len(w)-2)))
  H={}
  for a,bb,c in patterns:
   for v in range(N):
    h=b.var();H[(a,bb,c),v]=h
    b.ubrow({h:1,x[v,bb]:-1})
    def incident(letter):
     return [pairvar(v,u,bb,letter) for u in NEIGH[v] if pairvar(v,u,bb,letter) is not None]
    row={h:2 if a==c else 1}
    for j in incident(a):row[j]=row.get(j,0)-1
    b.ubrow(row)
    if a!=c:
     row={h:1}
     for j in incident(c):row[j]=row.get(j,0)-1
     b.ubrow(row)
  for w in WORDS:
   for pat,m in Counter(min(w[j:j+3],w[j:j+3][::-1]) for j in range(len(w)-2)).items():
    row={z[w]:m}
    for v in range(N):row[H[tuple(pat),v]]=row.get(H[tuple(pat),v],0)-1
    b.ubrow(row)
 print('vowel count',num_vowels,'cut histogram',dict(sorted(histogram.items())),'triangles',len(TRIANGLES),'maxcut',maxcut,flush=True)
 return b

if __name__=='__main__':
 ap=argparse.ArgumentParser()
 ap.add_argument('--lifted-counts',action='store_true')
 ap.add_argument('--global-edge-supply',action='store_true')
 ap.add_argument('--all-pair-counts',action='store_true')
 ap.add_argument('--wedges',action='store_true')
 ap.add_argument('--triangles',action='store_true')
 ap.add_argument('--global-cut',action='store_true')
 ap.add_argument('--vowel-global',action='store_true')
 ap.add_argument('--case',choices=['nonmax','max'],default=None)
 ap.add_argument('--time-limit',type=int,default=60)
 a=ap.parse_args()
 t0=perf_counter();b=build(a.wedges,a.triangles,a.global_cut,a.case,a.vowel_global,a.lifted_counts,a.global_edge_supply,a.all_pair_counts)
 print('build time',round(perf_counter()-t0,3),'s',flush=True)
 b.solve(a.time_limit)
