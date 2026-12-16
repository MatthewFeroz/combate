from pathlib import Path
import html
import json
import sys

shell=Path('web/shell.html').read_text()
runtime=Path(sys.argv[1]).read_text()
assert '</script' not in runtime.lower()
notices='\n\n'.join(name+'\n'+(Path('assets')/name).read_text() for name in ('CREDITS.txt','MHR-LICENSE.txt','OFL.txt'))
page=shell.replace('</html>','<pre hidden id="credits">'+html.escape(notices)+'</pre>\n</html>')
encoded=json.dumps(page).replace('<',r'\u003c')
Path(sys.argv[2]).write_text(page.replace('__FAULTLINE__',runtime).replace('__SHELL__',encoded,1))
