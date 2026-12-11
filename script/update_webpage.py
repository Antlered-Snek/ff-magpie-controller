from pathlib import Path

Import("env")	# type: ignore


project_dir = Path(env["PROJECT_DIR"])	# type: ignore
html_path = project_dir / "web" / "webpage.html"
cpp_path = project_dir / "web" / "webpage.cpp"

html = html_path.read_text(encoding="utf-8")
if ")HTML\"" in html:
    raise RuntimeError("webpage.html contains the raw-string terminator )HTML\"")

cpp = cpp_path.read_text(encoding="utf-8")
start_marker = 'R"HTML('
end_marker = ')HTML";'

start = cpp.find(start_marker)
end = cpp.find(end_marker, start + len(start_marker))
if start < 0 or end < 0:
    raise RuntimeError("Could not find the PAGE raw string in webpage.cpp")

new_cpp = cpp[: start + len(start_marker)] + "\n" + html.rstrip("\r\n") + "\n" + cpp[end:]
if new_cpp != cpp:
    cpp_path.write_text(new_cpp, encoding="utf-8")
