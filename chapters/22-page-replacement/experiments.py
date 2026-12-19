from pathlib import Path
import random, re, subprocess, sys, tempfile
sim = Path(sys.argv[1]).resolve()
def run(policy, args):
    s = subprocess.check_output([sys.executable, str(sim), '-c', '-p', policy, *args.split()], text=True)
    m = re.search(r'FINALSTATS hits (\d+)\s+misses (\d+)\s+hitrate ([\d.]+)',s)
    print(policy,*m.groups(),flush=True)
for seed in range(3):
    for policy in ('FIFO','LRU','OPT'):
        run(policy, f'-s {seed} -n 10')
for policy in ('FIFO','LRU','MRU'):
    seq = '0,1,2,3,4,5,4,5,4,5,4,5' if policy=='MRU' else '0,1,2,3,4,5,0,1,2,3,4,5'
    for n in (5,6):
        run(policy, f'-a {seq} -C {n}')
with tempfile.TemporaryDirectory() as tmp:
    file=Path(tmp)/'refs'
    for hot in (False,True):
        random.seed(0)
        def choose():
            if not hot: return random.randrange(100)
            return random.randrange(20) if random.random()<0.8 else random.randrange(20,100)
        file.write_text(''.join(f'{choose()}\n' for _ in range(10000)))
        for policy in ('FIFO','LRU','RAND','CLOCK','OPT'):
            run(policy,f'-f {file} -C 20')
        run('CLOCK',f'-f {file} -C 20 -b 1')
    trace=subprocess.run(['valgrind','--tool=lackey','--trace-mem=yes','/bin/ls'],cwd=tmp,stdout=subprocess.DEVNULL,stderr=subprocess.PIPE,text=True,check=True)
    pages=[int(x,16)>>12 for x in re.findall(r'^\s*[LSM]\s+([0-9a-fA-F]+),',trace.stderr,re.M)][:30000]
    print('data references',len(pages))
    file.write_text(''.join(f'{x}\n' for x in pages))
    for n in (2,4,8,16,32,64):
        run('LRU',f'-f {file} -C {n}')
