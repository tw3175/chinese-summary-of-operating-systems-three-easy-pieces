# Operating Systems: Three Easy Pieces · 中文笔记

## 虚拟化 · CPU

| 章节 | 中文笔记 | 打印版 | 教材原文 |
| --- | --- | --- | --- |
| 04 | [进程抽象](chapters/04-process/summary.md) | [PDF](chapters/04-process/ch04-process.pdf) | [The Abstraction: The Process](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-intro.pdf) |
| 05 | [进程 API](chapters/05-process-api/summary.md) | [PDF](chapters/05-process-api/ch05-process-api.pdf) | [Interlude: Process API](https://pages.cs.wisc.edu/~remzi/OSTEP/cpu-api.pdf) |

**第 4 章**　一个进程等待 I/O 时，CPU 可以做什么？沿着进程状态图，区分就绪、运行和阻塞。

**第 5 章**　运行 `ls -l | wc -l` 时，Shell 怎样创建进程、连接管道并等待命令结束？结合 C 代码追踪 `fork()`、`wait()` 和 `exec()` 的执行顺序。

章节目录中的页码对应英文教材的单章 PDF。每章的图示保存在同目录的 `images/` 下，打印版可离线阅读。

教材由 Remzi H. Arpaci-Dusseau 和 Andrea C. Arpaci-Dusseau 编写，见 [OSTEP 官网](https://pages.cs.wisc.edu/~remzi/OSTEP/)。
