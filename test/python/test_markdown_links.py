import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from check_markdown_links import LINK_PATTERN, prose


class MarkdownLinks(unittest.TestCase):
    def test_examples_are_not_document_links(self):
        markdown = """[first](a.md)
````markdown
[example](missing.md)
```
[still inside](missing.md)
````
  ~~~
[another example](missing.md)
  ~~~
[last](b.md)"""
        self.assertEqual(LINK_PATTERN.findall(prose(markdown)), ["a.md", "b.md"])
