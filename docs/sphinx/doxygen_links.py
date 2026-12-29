"""Link inline C++ references and package names in Sphinx guides."""

from collections import defaultdict
from pathlib import Path
import posixpath
import re
from xml.etree import ElementTree

from docutils import nodes


CPP_NAME = re.compile(r"^[A-Za-z_]\w*(?:::[A-Za-z_]\w*)*(?:\(\))?$")
TEMPLATE_NAME = re.compile(r"^(?:std::\w+)<([A-Za-z_]\w*(?:::[A-Za-z_]\w*)*)>$")
LINKED_KINDS = {"function", "enumeration", "typedef", "variable", "define"}


def _workspace_root(configuration_directory: Path) -> Path:
    for parent in (configuration_directory, *configuration_directory.parents):
        if (parent / "docs" / "doxygen" / "Doxyfile.theme").is_file():
            return parent
    raise RuntimeError("Could not locate the workspace Doxygen configuration")


def _add_symbol(symbol_index, name: str, package: str, filename: str, anchor: str = "") -> None:
    if not name or not filename:
        return
    destination = f"{package}/generated/doxygen/html/{filename}"
    if anchor:
        destination += f"#{anchor}"
    symbol_index[name].add((package, destination))
    short_name = name.rsplit("::", 1)[-1]
    symbol_index[short_name].add((package, destination))


def _member_symbols(symbol_index, compound, package: str, compound_name: str) -> None:
    for member in compound.findall("member"):
        if member.get("kind") not in LINKED_KINDS:
            continue
        member_name = member.findtext("name", default="")
        filename = member.findtext("anchorfile", default="")
        anchor = member.findtext("anchor", default="")
        if not member_name:
            continue
        qualified_name = f"{compound_name}::{member_name}" if compound_name else member_name
        lookup_name = f"{qualified_name}()" if member.get("kind") == "function" else qualified_name
        _add_symbol(symbol_index, lookup_name, package, filename, anchor)
        if member.get("kind") == "enumeration":
            for value in member.findall("enumvalue"):
                value_name = value.text or ""
                value_filename = value.get("file", "")
                value_anchor = value.get("anchor", "")
                _add_symbol(symbol_index, f"{qualified_name}::{value_name}", package,
                            value_filename, value_anchor)


def _symbol_index(configuration_directory: Path, workspace_root: Path, current_package: str):
    symbol_index = defaultdict(set)
    published_tags = (workspace_root / "docs_output").glob("*/generated/doxygen/*.tag")
    # rosdoc2 stages Doxygen before running Sphinx and publishes both afterward.
    staging_directory = configuration_directory.parent.parent / "output_staging"
    staged_tag = staging_directory / "generated" / "doxygen" / f"{current_package}.tag"
    tag_files = {
        tag_file.parent.parent.parent.name: tag_file for tag_file in sorted(published_tags)
    }
    if staged_tag.is_file():
        tag_files[current_package] = staged_tag
    for package, tag_file in tag_files.items():
        tag_root = ElementTree.parse(tag_file).getroot()
        for compound in tag_root.findall("compound"):
            compound_kind = compound.get("kind")
            compound_name = compound.findtext("name", default="")
            if compound_kind in {"class", "struct", "union"}:
                _add_symbol(symbol_index, compound_name, package,
                            compound.findtext("filename", default=""))
                _member_symbols(symbol_index, compound, package, compound_name)
            elif compound_kind == "namespace":
                # Namespace names often double as package names in the guides.
                # Index their members but do not turn package mentions into links.
                _member_symbols(symbol_index, compound, package, compound_name)
            elif compound_kind == "file":
                filename = compound.findtext("filename", default="")
                if filename and (tag_file.parent / "html" / filename).is_file():
                    directory = compound.findtext("path", default="")
                    file_path = posixpath.join(directory, compound_name)
                    for file_reference in {
                        compound_name,
                        file_path,
                        file_path.removeprefix("include/"),
                        f"src/{package}/{file_path}",
                    }:
                        _add_symbol(symbol_index, file_reference, package, filename)
                # Global declarations live in file compounds. Class members are
                # indexed from their own compounds to avoid duplicate targets.
                _member_symbols(symbol_index, compound, package, "")
    return symbol_index


def _symbol_target(text: str, symbol_index, current_package: str):
    symbol = text.strip()
    if symbol.endswith(")") and "(" in symbol:
        symbol = symbol[:symbol.index("(")] + "()"
    elif match := TEMPLATE_NAME.fullmatch(symbol):
        symbol = match.group(1)
    if symbol != text.strip() and not CPP_NAME.fullmatch(symbol):
        return None
    destinations = symbol_index.get(symbol, set())
    local_destinations = {item for item in destinations if item[0] == current_package}
    if local_destinations:
        destinations = local_destinations
    # A short name can refer to several classes or overloads. Leave it as
    # code unless its target is unambiguous.
    return next(iter(destinations))[1] if len(destinations) == 1 else None


def _link_symbols(application, document_tree, document_name):
    package = application.config.doxygen_links_package
    configuration_directory = Path(application.confdir)
    workspace_root = _workspace_root(configuration_directory)
    symbol_index = _symbol_index(configuration_directory, workspace_root, package)
    # Discover guides from source so links work regardless of package build order.
    package_guides = {
        config.parent.name: f"{config.parent.name}/index.html"
        for config in (workspace_root / "src").glob("*/rosdoc2.yaml")
        if config.parent.name != package and (config.parent / "package.xml").is_file()
    }
    source_directory = posixpath.dirname(
        f"{package}/{application.builder.get_target_uri(document_name)}"
    )
    for literal in list(document_tree.findall(nodes.literal)):
        parent = literal.parent
        while parent is not None and not isinstance(parent, (nodes.literal_block, nodes.reference)):
            parent = parent.parent
        if parent is not None:
            continue
        reference_text = literal.astext().strip()
        destination = package_guides.get(reference_text) or _symbol_target(
            reference_text, symbol_index, package
        )
        if destination is None:
            continue
        relative_destination = posixpath.relpath(destination, start=source_directory)
        reference = nodes.reference("", "", literal.deepcopy(), refuri=relative_destination)
        literal.replace_self(reference)


def setup(application):
    application.add_config_value("doxygen_links_package", "", "env")
    application.connect("doctree-resolved", _link_symbols)
    return {"parallel_read_safe": True, "parallel_write_safe": True}
