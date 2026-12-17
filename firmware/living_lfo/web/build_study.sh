#!/bin/sh
# Build the melody study page: every harbor's notes for 240 s at x1 (seed 1), as JSON, into
# study.html.  usage: sh firmware/living_lfo/web/build_study.sh -> build/living-lfo-study.html
# (Needs build/ll_render: sh build.sh first.)
set -e
cd "$(dirname "$0")"
./build/ll_render -t 240 -study build/study.json
python3 -c "
page = open('study.html').read()
data = open('build/study.json').read()
assert page.count('@@DATA@@') == 1
open('build/living-lfo-study.html', 'w').write(page.replace('@@DATA@@', data))
"
echo "build/living-lfo-study.html ($(wc -c < build/living-lfo-study.html) bytes)"
