from pathlib import Path
import struct
import sys


def envelope(path):
    for values in struct.iter_unpack('<3h3b8B5b',Path(path).read_bytes()):
        yield values[:3],values[3:6],values[6:10],values[10:14],values[14:]


with Path(sys.argv[-1]).open('w') as output:
    for index,path in enumerate(sys.argv[1:-1]):
        print(f'static constexpr SupportPoint surface{index}[]={{',file=output)
        for point in envelope(path):
            groups=['{'+','.join(map(str,group))+'}' for group in point]
            print('    {'+','.join(groups)+'},',file=output)
        print('};',file=output)
