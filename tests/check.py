#!/usr/bin/env python3
"""Compare both implementations with an independent overlapping-match oracle."""
import os,random,re,subprocess,tempfile
from pathlib import Path
root=Path(__file__).resolve().parents[1]
def oracle(text,pattern,ignore):
    source=text.upper() if ignore else text
    needle=pattern.upper() if ignore else pattern
    matches=[];start=0
    while (pos:=source.find(needle,start))>=0:
        matches.append((text.count('\n',0,pos)+1,pos-text.rfind('\n',0,pos)))
        start=pos+1
    return matches
rng=random.Random(42)
cases=[('', 'a',False),('aaaaaa','aaa',False),('abC abc ABC\nlast abc','abc',True),('a\n\nb\nabc\n','abc',False),('x'*1023+'needle'+'x'*2000,'needle',False),('short','muchlongerpattern',False),('abc\ndef\nabc\ndef','c\nd',False)]
for _ in range(16):
    text=''.join(rng.choice('abAB\n') for _ in range(rng.randrange(1,160)))
    cases.append((text,rng.choice(['ab','aaa','A','b\na']),rng.choice([True,False])))
checks=0
with tempfile.TemporaryDirectory() as tmp:
    f=Path(tmp)/'input.txt'
    for text,pattern,ignore in cases:
        f.write_text(text)
        expected=oracle(text,pattern,ignore)
        for executable,threads in [('kmp_serial',1)]+[('kmp',n) for n in [1,2,4,8]]:
            env=dict(os.environ,OMP_NUM_THREADS=str(threads),OMP_DYNAMIC='FALSE')
            args=[str(root/executable)]+(['-i'] if ignore else [])+[str(f),pattern]
            result=subprocess.run(args,env=env,text=True,capture_output=True,timeout=10,check=True)
            actual=[tuple(map(int,m)) for m in re.findall(r'\((\d+),(\d+)\):',result.stdout)]
            assert actual==expected,(executable,threads,repr(text),repr(pattern),expected,actual)
            checks+=1
    for executable in ['kmp','kmp_serial']:
        for args in [[],[str(f),''],['/nonexistent/spim-portfolio-input','a']]:
            result=subprocess.run([str(root/executable)]+args,capture_output=True,timeout=10,env=dict(os.environ,OMP_NUM_THREADS='2'))
            assert result.returncode!=0,(executable,args)
            checks+=1
print(f'PASS {checks} oracle and invalid-input checks (1/2/4/8 threads)')
