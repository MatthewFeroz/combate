from pathlib import Path
import html
import sys

shell=Path('web/shell.html').read_text()
runtime=Path(sys.argv[1]).read_text()
assert '</script' not in runtime.lower()
notices='\n\n'.join(path.name+'\n'+path.read_text() for path in sorted(Path('assets').glob('*.txt')))
page=shell.replace('</html>','<pre hidden id="credits">'+html.escape(notices)+'</pre>\n</html>')
Path(sys.argv[2]).write_text(page.replace('__FAULTLINE__',runtime))
