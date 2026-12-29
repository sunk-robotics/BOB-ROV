from pathlib import Path
import sys

workspace_root = next(
    parent for parent in Path(__file__).resolve().parents
    if (parent / 'docs' / 'sphinx' / 'doxygen_links.py').is_file()
)
sys.path.insert(0, str(workspace_root / 'docs' / 'sphinx'))
extensions = ['doxygen_links']
doxygen_links_package = 'control'

html_theme = 'shibuya'
rosdoc2_settings = {'override_theme': False}
html_static_path = ['_static']
html_css_files = ['table-wrap.css']
templates_path = ['_templates']

# Ignore Exhale pages left in the build directory by an earlier configuration.
exclude_patterns = ['generated/**']
