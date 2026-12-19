# 多级页表 · 30 条地址转换实测

[返回第 20 章](summary.md) · [官方模拟器](https://github.com/remzi-arpacidusseau/ostep-homework/tree/master/vm-smalltables)

~~~bash
cd ~/projects/operating-systems/ostep-homework/vm-smalltables
for seed in 0 1 2; do
    python3 paging-multilevel-translate.py -s "$seed" -c
done
~~~

## 手算第一条

模拟器采用 32 B 页和 1 B 表项。15 位 VA 拆成 5 + 5 + 5 位。表项最高位表示有效性，低 7 位存 PFN。此处 PDBR 输出的是目录所在的页框号。

1. 种子 0 的 VA `0x611c` 拆成 `11000 | 01000 | 11100`，即 24、8、28。
2. 目录页框号 108。读取地址 108 × 32 + 24 = 3480，得到 PDE `0xa1`。最高位为 1，低七位为 33。
3. 读取地址 33 × 32 + 8 = 1064，得到 PTE `0xb5`。有效，页框号为 53。
4. 数据地址 53 × 32 + 28 = 1724 = `0x6bc`。读取该地址得到 `0x08`。

## 访存统计

假设无 TLB 和 Cache，不计取指及异常处理。PDE 无效时只读目录，PTE 无效时查表两次，成功时再读取一次数据。

| 种子 | 目录页框 | PDE 无效 | PTE 无效 | 成功 | 仅查表 | 含数据 |
| --- | --- | --- | --- | --- | --- | --- |
| 0 | 108 | 0 | 6 | 4 | 20 | 24 |
| 1 | 17 | 1 | 4 | 5 | 19 | 24 |
| 2 | 122 | 2 | 3 | 5 | 18 | 23 |

## 逐项核对

| 种子 | VA | PDE 内容 | PTE 内容 | PA 或失败原因 | 含数据访存次数 |
| --- | --- | --- | --- | --- | --- |
| 0 | 0x611c | 0xa1 | 0xb5 | 0x6bc | 3 |
| 0 | 0x3da8 | 0xd6 | 0x7f | PTE 无效 | 2 |
| 0 | 0x17f5 | 0xd4 | 0xce | 0x9d5 | 3 |
| 0 | 0x7f6c | 0xff | 0x7f | PTE 无效 | 2 |
| 0 | 0x0bad | 0xe0 | 0x7f | PTE 无效 | 2 |
| 0 | 0x6d60 | 0xc2 | 0x7f | PTE 无效 | 2 |
| 0 | 0x2a5b | 0xd5 | 0x7f | PTE 无效 | 2 |
| 0 | 0x4c5e | 0xf8 | 0x7f | PTE 无效 | 2 |
| 0 | 0x2592 | 0x9e | 0xbd | 0x7b2 | 3 |
| 0 | 0x3e99 | 0xd6 | 0xca | 0x959 | 3 |
| 1 | 0x6c74 | 0xa0 | 0xe1 | 0xc34 | 3 |
| 1 | 0x6b22 | 0xd2 | 0xc7 | 0x8e2 | 3 |
| 1 | 0x03df | 0xda | 0x85 | 0x0bf | 3 |
| 1 | 0x69dc | 0xd2 | 0x7f | PTE 无效 | 2 |
| 1 | 0x317a | 0x98 | 0xb5 | 0x6ba | 3 |
| 1 | 0x4546 | 0xa1 | 0x7f | PTE 无效 | 2 |
| 1 | 0x2c03 | 0xc4 | 0xd7 | 0xae3 | 3 |
| 1 | 0x7fd7 | 0x92 | 0x7f | PTE 无效 | 2 |
| 1 | 0x390e | 0x7f | — | PDE 无效 | 1 |
| 1 | 0x748b | 0x80 | 0x7f | PTE 无效 | 2 |
| 2 | 0x7570 | 0xb3 | 0x7f | PTE 无效 | 2 |
| 2 | 0x7268 | 0xde | 0xe5 | 0xca8 | 3 |
| 2 | 0x1f9f | 0xaf | 0x7f | PTE 无效 | 2 |
| 2 | 0x0325 | 0x82 | 0xdd | 0xba5 | 3 |
| 2 | 0x64c4 | 0xb8 | 0x7f | PTE 无效 | 2 |
| 2 | 0x0cdf | 0x9d | 0x97 | 0x2ff | 3 |
| 2 | 0x2906 | 0x7f | — | PDE 无效 | 1 |
| 2 | 0x7a36 | 0x8a | 0xe6 | 0xcd6 | 3 |
| 2 | 0x21e1 | 0x7f | — | PDE 无效 | 1 |
| 2 | 0x5149 | 0xbb | 0x81 | 0x029 | 3 |
