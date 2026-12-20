#include <iostream>

int pong(int pong_in);
int ping(int ping_in); 
    



int main() {

    int num = 10;
    {
        int num = 5;
        {
            int num = 0;
        }
    }
    pong(num);

    return 0;

}


int pong(int pong_in) {
    std::cout << "Pong in = " << pong_in << "\n";
    if (--pong_in <= 0) return 0;

    return ping(pong_in);
}
int ping(int ping_in) {
    std::cout << "Ping in = " << ping_in << "\n";
    if (--ping_in <= 0) return 0;

    return pong(ping_in);
}

// ^done,func="pong(int)",linkage="_Z4pongi",level="0",frame_stack="0x7fffffffdcd0",frame_code="0x0000555555555169",pc="0x555555555174",variables=[{name="pong_in",type="int",line="19",depth="0",arg="1",block_start="0x555555555169",block_end="0x5555555551d5",addr="0x7fffffffdcbc"}] 
//
//
//
//


