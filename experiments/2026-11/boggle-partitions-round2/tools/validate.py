from pathlib import Path
import sys
def compare(a,b,rows,cols):
    def canonical(s):
        out=[]
        for t in range(1+(rows==cols)):
            for fx in (0,1):
                for fy in (0,1):
                    v=''
                    for i in range(rows):
                        for j in range(cols):
                            r,c=(j,i) if t else (i,j)
                            if fx:r=rows-1-r
                            if fy:c=cols-1-c
                            v+=s[r*cols+c]
                    out.append(v)
        return min(out)
    def hits(f):
        seen=set()
        for l in open(f):
            a=l.split()
            if a and a[0]=='hit':
                if len(a)==3: s,board=int(a[1]),a[2]
                else:board,s=a[-2],int(a[-1])
                seen.add((canonical(board),s))
        return seen
    b1,b2=hits(a),hits(b)
    assert b1==b2,(len(b1),len(b2),list(b1-b2)[:8],list(b2-b1)[:8])
    print(len(b1),'canonical threshold hits match',min((s for _,s in b1),default=0),max((s for _,s in b1),default=0))
if __name__=='__main__':compare(sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4]))
