"""Single-stream CUDA replay for the desktop's fixed GPT-SoVITS decoder."""
import torch
from torch.nn import functional as F
from gsv.AR.models.utils import sample

class Replay:
    def __init__(self,model):
        self.model=model
        self.original=model.infer_panel
        self.graph=None
        self.stream=torch.cuda.Stream()
        self.enabled=True

    def step(self):
        # Keep addresses stable across tokens. Mask all unused cache slots.
        x=self.input
        visible=self.slots<=self.position
        for block,kcache,vcache in zip(self.model.t2s_transformer.blocks,self.keys,self.values):
            q,k,v=F.linear(x,block.qkv_w,block.qkv_b).chunk(3,dim=-1)
            kcache.index_copy_(1,self.position,k)
            vcache.index_copy_(1,self.position,v)
            h=block.num_heads
            def heads(t):return t.view(1,-1,h,block.hidden_dim//h).transpose(1,2)
            attn=F.scaled_dot_product_attention(heads(q),heads(kcache),heads(vcache),visible.view(1,1,1,-1))
            x=x+F.linear(attn.transpose(1,2).reshape_as(x),block.out_w,block.out_b)
            x=F.layer_norm(x,[block.hidden_dim],block.norm_w1,block.norm_b1,block.norm_eps1)
            x=x+block.mlp.forward(x)
            x=F.layer_norm(x,[block.hidden_dim],block.norm_w2,block.norm_b2,block.norm_eps2)
        return self.model.ar_predict_layer(x[:,-1])

    def capture(self,xy,keys):
        self.input=torch.zeros_like(xy[:,:1].contiguous())
        self.position=torch.zeros(1,device=xy.device,dtype=torch.long)
        self.slots=torch.arange(self.capacity,device=xy.device)
        self.keys,self.values=([k.new_zeros((1,self.capacity,k.shape[-1])) for k in keys] for _ in range(2))
        for _ in range(3):self.step()
        graph=torch.cuda.CUDAGraph()
        with torch.cuda.graph(graph,stream=self.stream):
            self.output=self.step()
        self.graph=graph

    @torch.no_grad()
    def run(self,x,x_lens,prompts,bert_feature,top_k=-100,top_p=100,early_stop_num=-1,temperature=1.,repetition_penalty=1.35,**kwargs):
        m=self.model
        x=m.ar_text_position(m.ar_text_embedding(x)+m.bert_proj(bert_feature.transpose(1,2)))
        y=prompts
        xy=torch.cat([x,m.ar_audio_position(m.ar_audio_embedding(y))],1)
        n=xy.size(1)
        mask=torch.ones((n,n),device=x.device,dtype=torch.bool).triu(1)
        mask[:x.size(1),:x.size(1)]=False
        mask=mask[None,None].expand(1,m.num_head,n,n)
        dec,keys,values=m.t2s_transformer.process_prompt(xy,mask,None)
        logits=m.ar_predict_layer(dec[:,-1])
        limit=min(1499,early_stop_num if early_stop_num>=0 else 1499)
        check=self.graph is None
        if check:
            self.capacity=2048
            self.capture(xy,keys)
        for cache,src in zip(self.keys+self.values,keys+values):
            cache[:,:n].copy_(src)
        self.position.fill_(n)
        pos=m.ar_audio_position
        for i in range(limit+1):
            if i<11:logits=logits[:,:-1]
            token=sample(logits,y,top_k=top_k,top_p=top_p,repetition_penalty=repetition_penalty,temperature=temperature)[0]
            if i==limit or (i>=11 and ((logits.argmax()==m.EOS)|(token[0,0]==m.EOS)).item()):
                return y,i
            y=torch.cat((y,token),dim=1)
            if n+i>=self.capacity:
                return None
            emb=m.ar_audio_embedding(y[:,-1:])
            self.input.copy_(emb*pos.x_scale+pos.alpha*pos.pe[:,prompts.size(1)+i])
            self.graph.replay()
            logits=self.output
            if check and i==0:
                ref=m.t2s_transformer.decode_next_token(self.input,keys,values)[0]
                torch.testing.assert_close(logits,m.ar_predict_layer(ref[:,-1]),atol=.08,rtol=.015)
                print('Voice graph verified',flush=True)
            self.position.add_(1)

    def __call__(self,*a,**kw):
        if self.enabled and len(a)>=4 and a[2] is not None and a[0].shape[0]==1 and a[0].size(1)+a[2].size(1)<1800:
            stream=torch.cuda.current_stream()
            self.stream.wait_stream(stream)
            try:
                with torch.cuda.stream(self.stream):
                    out=self.run(*a,**kw)
                    if out is not None:return out
            except Exception as e:
                self.enabled=False
                print('Voice graph fallback',type(e).__name__,str(e)[:300],flush=True)
            finally:
                stream.wait_stream(self.stream)
        return self.original(*a,**kw)

def install(model):
    accel=Replay(model)
    model.accelerator=accel
    model.infer_panel=accel
