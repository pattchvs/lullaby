"""XML backend: lxml when installed, otherwise the parser that ships with Python.

Only what both have in common is used in this package. In particular there is no
getparent(), and an element must never be placed in two places: copy it.
"""
try:
    from lxml import etree
    USING_LXML = True
except ImportError:
    import xml.etree.ElementTree as etree
    USING_LXML = False

Element = etree.Element
SubElement = etree.SubElement


def parse(data):
    """Parse bytes and return the root element, keeping comments and spacing."""
    if USING_LXML:
        # huge_tree: deeply nested groups go past the default limits.
        parser = etree.XMLParser(huge_tree=True, resolve_entities=False, no_network=True)
    else:
        parser = etree.XMLParser(target=etree.TreeBuilder(insert_comments=True))
    return etree.fromstring(data, parser)


def serialize(root):
    """Return the document as bytes, in the form Synfig writes it."""
    body = etree.tostring(root, encoding="unicode")
    return ('<?xml version="1.0" encoding="UTF-8"?>\n' + body.rstrip() + "\n").encode("utf-8")


def elements(parent):
    """Child elements without comments."""
    return [child for child in parent if isinstance(child.tag, str)]
