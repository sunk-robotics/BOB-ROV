"""Build the Shibuya landing page for the workspace documentation."""

from pathlib import Path
from xml.etree import ElementTree

from docutils import nodes
from docutils.parsers.rst import Directive
from sphinx.errors import SphinxError


project = "BOB ROV"
html_theme = "shibuya"
html_static_path = ["../_static"]
html_css_files = ["table-wrap.css"]

workspace_root = Path(__file__).resolve().parents[2]


class WorkspacePackages(Directive):
    def run(self):
        documentation_directory = workspace_root / "docs_output"
        package_manifests = {
            manifest.parent.name: manifest
            for pattern in ("src/*/package.xml", "docs/vendor/*/package.xml")
            for manifest in workspace_root.glob(pattern)
        }
        package_list = nodes.bullet_list()
        for _, manifest in sorted(package_manifests.items()):
            package = ElementTree.parse(manifest).getroot()
            package_name = package.findtext("name")
            if not package_name:
                raise SphinxError(f"Missing package name in {manifest}")

            guide_path = Path(package_name) / "index.html"
            if not (documentation_directory / guide_path).is_file():
                raise SphinxError(f"Missing built package guide: {guide_path}")

            entry = nodes.paragraph()
            entry += nodes.reference("", package_name, refuri=guide_path.as_posix())
            description = package.find("description")
            if description is not None:
                description_text = " ".join("".join(description.itertext()).split())
                if description_text and not description_text.startswith("TODO:"):
                    entry += nodes.Text(f" — {description_text}")

            api_path = Path(package_name) / "generated/doxygen/html/index.html"
            if (documentation_directory / api_path).is_file():
                entry += nodes.Text(" · ")
                entry += nodes.reference(
                    "", "C++ API", refuri=api_path.as_posix(), reftitle=f"{package_name} C++ API"
                )
            package_list += nodes.list_item("", entry)

        return [package_list]


def setup(application):
    application.add_directive("workspace-packages", WorkspacePackages)
    return {"parallel_read_safe": True, "parallel_write_safe": True}
