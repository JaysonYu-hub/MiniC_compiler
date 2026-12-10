// 预期：i=6，sum=15，safe=true，return=15。
int main() {
    int i = 1, sum = 0;
    while (i <= 5) {
        sum = sum + i;
        i = i + 1;
    }
    // 右侧含除零，但根据短路语义不应执行。
    bool safe = true || (1 / 0 > 0);
    return sum;
}
