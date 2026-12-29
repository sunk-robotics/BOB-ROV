project = 'BNO055 vendor package'
html_theme = 'shibuya'
rosdoc2_settings = {'override_theme': False}
html_static_path = ['_static']
html_css_files = ['table-wrap.css']

# Keep the package guide focused on the ROS wrapper and link to the original library README.
exclude_patterns = [
    '__readme_include.rst',
    'standard_docs/README.rst',
    'standard_docs/original/README.md',
]
