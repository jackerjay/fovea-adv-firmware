// Tiny offline peer for the actual Python protocol implementation.
#include <cassert>
#include "BridgeProof.hpp"
using namespace dot;

int main(){
  BridgeProof proof;
  uint8_t nonce[16],raw[72]{},in[49]{};
  for(int i=0;i<16;i++){proof.device[i]=i;nonce[i]=0x20+i;}
  proof.reset(nonce);
  bool ready=false;
  int op;
  while((op=getchar())!=EOF){
    bool ok=false;
    nonce[0]++;
    switch(op){
      case '?':proof.status(raw,ready);fwrite(raw,1,sizeof(raw),stdout);fflush(stdout);continue;
      case 'O':proof.open(100,nonce);ready=false;ok=true;break;
      case 'D':proof.reset(nonce);ready=false;ok=true;break;
      case 'T':proof.expire(60100);ok=true;break;
      case 'C':if(proof.pending){proof.commit(nonce);ok=true;}break;
      case 'P':
        assert(fread(in,1,49,stdin)==49);
        if(in[0]=='B')ok=proof.propose(in,101);
        else if((ok=proof.authenticate(in,nonce)))ready=false;
        break;
      case 'W':
        assert(fread(in,1,32,stdin)==32);
        ok=proof.accept(in,32);if(ok&&in[1]==Beat)ready=true;break;
      default:return 1;
    }
    putchar(ok?'1':'0');fflush(stdout);
  }
}

