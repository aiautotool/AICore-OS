"""Host-only reference trainer; exported weights are native freestanding C arrays."""
import pathlib
import torch
from torch import nn
import torch.nn.functional as F

torch.manual_seed(17)
torch.set_num_threads(1)
corpus = ["ai runs on cpu", "os boots on vm", "cpu reads model", "model predicts token", "vm runs ai", "kernel manages memory", "memory stores model", "ai predicts token", "cpu runs ai", "os manages memory", "token follows token", "kernel boots on vm"]
vocab = ['<bos>', '<eos>'] + sorted(set(' '.join(corpus).split()))
D, T = 16, 8
V = len(vocab)
class Tiny(nn.Module):
    def __init__(self):
        super().__init__()
        for name, shape in [('emb',(V,D)),('pos',(T,D)),('wq',(D,D)),('wk',(D,D)),('wv',(D,D)),('wo',(D,D)),('w1',(D,D)),('w2',(D,D)),('out',(D,V))]:
            setattr(self,name,nn.Parameter(torch.randn(*shape)*0.2))
    def forward(self, ids):
        x=self.emb[ids]+self.pos[:ids.shape[1]]
        a=(x@self.wq)@(x@self.wk).transpose(-1,-2)/(D**0.5)
        a=a.masked_fill(torch.ones(ids.shape[1],ids.shape[1],dtype=torch.bool).triu(1),float('-inf'))
        x=x+(a.softmax(-1)@(x@self.wv))@self.wo
        x=x+F.relu(x@self.w1)@self.w2
        return x@self.out
m=Tiny(); opt=torch.optim.Adam(m.parameters(),lr=0.025)
seqs=[[0]+[vocab.index(t) for t in line.split()]+[1] for line in corpus]
a=torch.tensor([s+[1]*(T+1-len(s)) for s in seqs]); mask=torch.tensor([[i<len(s)-1 for i in range(T)] for s in seqs])
for _ in range(500):
    opt.zero_grad(); logits=m(a[:,:-1]); loss=F.cross_entropy(logits[mask],a[:,1:][mask]); loss.backward(); opt.step()
print('training loss',float(loss.detach()))
path=pathlib.Path(__file__).resolve().parents[1]/'ai'/'transformer'/'weights.h'
with path.open('w') as f:
    f.write(f'/* Original toy transformer weights. See tools/train.py. */\n#define V {V}\n#define D {D}\n#define T {T}\n')
    f.write('static const char *const vocab[V] = {'+','.join('"'+s+'"' for s in vocab)+'};\n')
    for name,p in m.named_parameters():
        flat=p.detach().flatten().tolist(); f.write(f'static const float {name}[{len(flat)}] = {{\n')
        for i in range(0,len(flat),8): f.write(','.join(f'{n:.9e}f' for n in flat[i:i+8])+',\n')
        f.write('};\n')
    ref=m(torch.tensor([[0,vocab.index('ai')]])).detach()[0,-1]
    f.write('static const float test_logits[V] = {'+','.join(f'{n:.9e}f' for n in ref.tolist())+'};\n')
