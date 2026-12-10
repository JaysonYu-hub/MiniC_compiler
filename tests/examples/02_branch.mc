// 预期：result=12，内层 x=100，外层 x=7。
int x = 7;
int result;
if (x >= 5) {
    result = x + 5;
    int x = 100;
} else {
    result = 0;
}
bool positive = result > 0;
