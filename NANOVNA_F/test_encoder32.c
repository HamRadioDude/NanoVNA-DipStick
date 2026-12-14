#include <assert.h>
#include <stdio.h>
#include "encoder32.h"
int main(void) {
  const unsigned cycle[] = {3,2,0,1};
  for(int i=0;i<4;i++){
    for(int d=-1;d<=1;d+=2) {
      Encoder32 e={cycle[i],0};
      int total=0;
      for(int n=1;n<=400;n++){
        unsigned last=e.previous, next=cycle[(i+d*n+400)&3];
        for(int push=0;push<2;push++)
          assert(encoder_phase(((next&1)<<7)|((next&2)<<8)|(push<<8))==next);
        for(int wait=0;wait<8;wait++) assert(!encoder_update(&e,last));
        if(n%4!=0) {
          assert(!encoder_update(&e,next));
          assert(!encoder_update(&e,last));
        }
        total+=encoder_update(&e,next);
        assert(total==d*(n/4));
      }
      assert(!encoder_update(&e,cycle[(i+1)&3]));
      assert(!encoder_update(&e,cycle[i]));
      assert(!encoder_update(&e,cycle[(i+2)&3]));
      assert(!e.quarter_steps);
    }
  }
  puts("passed 800 cycles, bounce, reverse, invalid and push inputs");
}
