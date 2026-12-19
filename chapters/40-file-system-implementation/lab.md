# 复制、链接与挂载

[第 40 章](summary.md) · [WSL 实验脚本](links.sh)

以下三种写法分别假设目标文件不存在。对照实验使用不同的目标名。

## 1. 普通复制（cp）

```bash
cp a.txt b.txt
```

两个文件：

- 文件内容相同。
- inode 不同。
- 通常拥有独立的数据块。
- 修改 a.txt 不会影响 b.txt。

支持 Copy-on-Write 的文件系统可能暂时共享数据块，但 inode 仍然不同。

## 2. 硬链接（Hard Link）

```bash
ln a.txt b.txt
```

两个文件名指向同一个 inode，本质上是同一个文件。

通过 a.txt 修改文件内容，通过 b.txt 也能看到变化。

## 3. 软链接（Symbolic Link）

```bash
ln -s a.txt b.txt
```

软链接拥有自己的 inode，但存储的是目标文件的路径。

## 4. 在 Linux 中验证

```bash
echo "Hello World" > a.txt

cp a.txt copy.txt
ln a.txt hard.txt
ln -s a.txt soft.txt

ls -li
```

可能得到：

```text
12345 -rw-r--r-- 2 user user 12 a.txt
12346 -rw-r--r-- 1 user user 12 copy.txt
12345 -rw-r--r-- 2 user user 12 hard.txt
12347 lrwxrwxrwx 1 user user  5 soft.txt -> a.txt
```

第一列就是 inode number。

## 5. 考试重点对比

| 特征 | cp | ln | ln -s |
| --- | --- | --- | --- |
| 创建新 inode | 是 | 否 | 是 |
| 共享同一文件内容 | 否 | 是 | 通过路径访问 |
| 原文件 link count 增加 | 否 | 是 | 否 |
| 删除原文件名后仍可访问 | 是 | 是 | 通常否 |
| 可以跨文件系统 | 是 | 否 | 是 |

记住：文件名不是文件本身，而是目录中指向 inode 的一个映射。

一个 inode 可以对应多个文件名，这正是 Hard Link 的本质。

## WSL 实测

运行 `bash links.sh`，脚本会创建独立的临时目录并输出路径，保留示例供检查。以下是一次运行的结果，inode 号随环境变化。

| 名称 | inode | 链接数 | 改写 a.txt 后读取 |
|---|---:|---:|---|
| a.txt | 2189 | 2 | Updated |
| hard.txt | 2189 | 2 | Updated |
| copy.txt | 2190 | 1 | Hello World |
| soft.txt | 2191 | 1 | Updated |

把 a.txt 改名为 renamed.txt 后，hard.txt 仍指向 2189。soft.txt 中保存的路径仍是 a.txt，因此变成悬空链接。

另一个实验写入 3 × 4096 字节，得到 `12288 bytes, 24 blocks of 512 bytes`。这里 24 是分配空间的统计单位数，与本例的 3 个 4 KiB 块表示同样的空间。稀疏文件的分配空间可能小于逻辑长度。

# 挂载（Mount）

挂载（Mount）就是将一个文件系统接入操作系统现有的目录树，使用户能够通过某个目录访问该文件系统中的文件。

Linux 不像 Windows 那样主要通过 C:\、D:\ 区分磁盘，而是将不同的文件系统统一组织在以 / 为根的目录树下。

## 1. 挂载前与挂载后

```text
挂载前  /mnt/usb/ → 原文件系统的目录内容
挂载后  /mnt/usb/ → U 盘文件系统的根目录
卸载后  /mnt/usb/ → 原目录内容重新可见
```

挂载并没有复制任何文件，也没有移动磁盘上的数据，只是建立了文件系统与目录树之间的连接。

## 2. Linux 如何挂载？

以下是命令示例，假设设备确实是 `/dev/sdb1`。实际使用前可通过 `lsblk -f` 核对设备。

```bash
/dev/sdb1
```

首先创建一个目录：

```bash
sudo mkdir /mnt/usb
```

然后执行：

```bash
sudo mount /dev/sdb1 /mnt/usb
```

其中：

| 参数 | 含义 |
| --- | --- |
| /dev/sdb1 | 块设备分区 |
| /mnt/usb | Mount Point（挂载点） |
| mount | 将文件系统接入目录树 |

现在就可以执行：

```bash
cd /mnt/usb
ls
```

访问 U 盘中的文件。

卸载则使用：

```bash
cd ~
sudo umount /mnt/usb
```

卸载不会删除 U 盘中的文件。

## 3. 挂载时 Kernel 做了什么？

在本地磁盘文件系统的典型首次挂载中，内核识别文件系统类型，读取并检查超级块，取得根目录，再在当前挂载命名空间中将其接到挂载点。

之后，Kernel 在进行 Path Traversal（路径遍历）时，如果遇到挂载点，就会进入被挂载的文件系统，从它的根目录继续查找。

## 4. 你其实已经使用过挂载

你之前在 WSL 中使用过：

```bash
cd /mnt/c/Users/
```

这里的 /mnt/c 就是 Windows C 盘在 WSL 中的挂载点。

你能够在 Linux 中访问 Windows 的文件，正是因为 WSL 将 Windows 的文件系统接入了 Linux 的目录树。

## 5. Format、Mount、Unmount 的区别

| 操作 | 含义 |
| --- | --- |
| Format | 初始化磁盘上的文件系统结构 |
| Mount | 将文件系统接入目录树 |
| Unmount | 将文件系统从目录树断开 |

Format 会建立 Superblock、Bitmap、Inode Table 等文件系统所需的结构（具体取决于文件系统类型），而 Mount 是让操作系统识别并使用这些结构。

一句话理解：挂载就是给一个独立的文件系统在 Linux 目录树中提供一个访问入口。
