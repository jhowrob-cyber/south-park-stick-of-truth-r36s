# filme "casca": cabecalho Bink 2 verdadeiro com quadros vazios, no tamanho novo. A imagem vem do .spv.
import sys,struct
orig,saida,l,a=sys.argv[1],sys.argv[2],int(sys.argv[3]),int(sys.argv[4])
f=open(orig,'rb'); h=bytearray(f.read(44)); n,=struct.unpack_from('<I',h,8)
tab=struct.unpack('<%dI'%(n+1),f.read(4*(n+1)))
f.seek(tab[0]&~1); q0=f.read(64); print('orig',n,'quadro0',q0[:48].hex(' ',4))
f.seek(tab[1]&~1); print('quadro1',f.read(48).hex(' ',4), 'chaves',sum(x&1 for x in tab))
T=64; base=44+4*(n+1); novo=[(base+T*i)|(tab[i]&1) for i in range(n)]+[base+T*n]
corpo=(q0[:T])*n
struct.pack_into('<I',h,12,T); struct.pack_into('<II',h,20,l,a)
d=bytes(h)+struct.pack('<%dI'%(n+1),*novo)+corpo
d=d[:4]+struct.pack('<I',len(d)-8)+d[8:]
open(saida,'wb').write(d); print(saida,len(d))
