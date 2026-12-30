import sys,struct,compression.zstd as z
raw,saida,l,a,rapido=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4]),len(sys.argv)>5
d=open(raw,'rb').read(); i=0; q=[]
c=z.ZstdCompressor(level=6 if rapido else 19)
while i<len(d):
    n,=struct.unpack_from('<I',d,i); q.append(c.compress(d[i+4:i+4+n],mode=c.FLUSH_FRAME) if 0 else z.compress(d[i+4:i+4+n],level=6 if rapido else 19)); i+=4+n
o=open(saida,'wb'); o.write(b'SPV1'+struct.pack('<III',l,a,len(q)))
for x in q: o.write(struct.pack('<I',len(x))+x)
o.close(); t=sorted(len(x) for x in q)
print(saida,len(q),'quadros',o and round((sum(t)+16+4*len(q))/1048576,1),'MB; maior',t[-1])
