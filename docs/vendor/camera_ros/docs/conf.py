project = 'camera_ros package integration'
html_theme = 'shibuya'
rosdoc2_settings = {'override_theme': False}
html_static_path = ['_static']
html_css_files = ['table-wrap.css']

# Keep the upstream driver README out of the wrapper guide.
exclude_patterns = [
    '__readme_include.rst',
    'standard_docs/README.rst',
    'standard_docs/original/README.md',
]
