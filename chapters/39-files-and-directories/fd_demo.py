import os
import tempfile

with tempfile.TemporaryDirectory() as folder:
    path = os.path.join(folder, "a.txt")
    with open(path, "wb") as out:
        out.write(b"ABCDEFGHIJ")
    a = os.open(path, os.O_RDONLY)
    b = os.open(path, os.O_RDONLY)
    c = os.dup(a)
    print("open, open, dup:", os.read(a, 2), os.read(b, 2), os.read(c, 2))
    pid = os.fork()
    if pid == 0:
        os._exit(0 if os.read(a, 2) == b"EF" else 1)
    _, status = os.waitpid(pid, 0)
    if status != 0:
        raise RuntimeError("child read failed")
    print("after child:", os.lseek(a, 0, os.SEEK_CUR))
    os.unlink(path)
    print("links:", os.fstat(a).st_nlink, "read:", os.read(a, 2))
    for fd in (a, b, c):
        os.close(fd)
