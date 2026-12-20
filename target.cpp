
void depth3(bool flag) {
    int fun;
    if (flag) depth3(false);
}

void depth2(bool flag) {
    int yay;
    depth3(true);
}

void depth1(bool flag) {
    if (flag) {
        depth2(false);
    }

    depth3(false);
}

int main() {

    depth1(true);
}
