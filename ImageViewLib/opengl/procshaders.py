#!/usr/bin/env python3
"""
This script scans a folder, reads every shader source file, and generates a
C/C++ header file that contains a 'const char*' global variable for each file.
The variable name is derived from the file's path (with extensions removed and
non-alphanumeric characters replaced by underscores). The variable holds the
entire content of the file as a string literal. A C++ lookup table mapping
relative paths and basenames to the generated strings is emitted as well.
"""

import os
import sys
import re

SHADER_EXTENSIONS = { '.vert', '.frag', '.glsl' }
STRING_CHUNK_SIZE = 4096

def sanitize_identifier(path: str) -> str:
    """
    Convert a file path (relative to the root folder) into a valid C identifier.
    Steps:
    1. Remove the file extension (last dot and everything after it).
    2. Replace directory separators (os.sep) with underscores.
    3. Replace any character that is not a letter, digit, or underscore with '_'.
    4. Ensure the identifier does not start with a digit (prepend an underscore if needed).

    Args:
        path: File path (e.g., "subdir/example.txt" or "data.bin").

    Returns:
        A valid C identifier (e.g., "subdir_example" or "_data").
    """
    # Remove the file extension (everything after the last dot)
    base = os.path.splitext(path)[0]

    # Replace path separators with underscores (cross-platform)
    base = base.replace(os.sep, '_')

    # Replace any non-alphanumeric/underscore character with '_'
    base = re.sub(r'[^a-zA-Z0-9_]', '_', base)

    # If the first character is a digit, prepend an underscore to make it a valid identifier
    if base and base[0].isdigit():
        base = '_' + base

    # If the identifier becomes empty (e.g., file named "_") use a fallback
    if not base:
        base = '_empty_name'

    return base

def escape_c_string(content: str) -> str:
    """
    Escape a string so that it can be used as a C string literal.
    Handles newlines, quotes, backslashes, and other control characters.

    Args:
        content: The raw string to escape.

    Returns:
        The escaped string suitable for placing inside double quotes in C code.
    """
    # Escape backslash first to avoid double escaping
    escaped = content.replace('\\', '\\\\')
    # Escape double quote
    escaped = escaped.replace('"', '\\"')
    # Escape newline
    escaped = escaped.replace('\n', '\\n')
    # Escape carriage return
    escaped = escaped.replace('\r', '\\r')
    # Escape tab
    escaped = escaped.replace('\t', '\\t')
    # Additional control characters (optional, but good for robustness)
    # For simplicity, we only cover the most common ones.
    return escaped

def format_string_literal(content: str, indent: str) -> list:
    """
    Split a string into adjacent C string literal chunks.

    MSVC rejects a single string literal larger than 65535 bytes, and several
    Anime4K shaders are much larger than that. Adjacent literals are
    concatenated by the compiler, so chunking keeps the generated header valid.
    """
    chunks = [content[i:i + STRING_CHUNK_SIZE]
              for i in range(0, len(content), STRING_CHUNK_SIZE)]
    if not chunks:
        chunks = ['']
    return [f'{indent}"{escape_c_string(chunk)}"' for chunk in chunks]

def generate_header_content(file_entries: list) -> str:
    """
    Generate the complete header file content as a string.

    Args:
        file_entries: A list of (relative_path, variable_name, raw_content)
                      tuples.

    Returns:
        A string containing the header guard, declarations, and lookup table type.
    """
    header_lines = [
        "#ifndef GENERATED_STRINGS_H",
        "#define GENERATED_STRINGS_H",
        "",
        "/**",
        " * @file shaders_string.h",
        " * @brief Automatically generated declarations for shader sources.",
        " * @note Do not edit manually. Regenerate with the Python script.",
        " */",
        ""
    ]

    for relative_path, var_name, raw_content in file_entries:
        header_lines.append(f"extern const char {var_name}[];")

    header_lines.extend([
        "",
        "struct ShaderStringEntry",
        "{",
        "    const char* path;",
        "    const char* name;",
        "    const char* source;",
        "};",
        "",
        "extern const ShaderStringEntry shader_string_entries[];",
        "extern const unsigned int shader_string_entries_count;",
        "",
        "#endif /* GENERATED_STRINGS_H */"
    ])

    return "\n".join(header_lines)


def generate_source_content(file_entries: list) -> str:
    """
    Generate the single translation unit that owns all shader source strings.
    """
    source_lines = [
        '#include "shaders_string.h"',
        ""
    ]

    for relative_path, var_name, raw_content in file_entries:
        source_lines.append(f"const char {var_name}[] =")
        source_lines.extend(format_string_literal(raw_content, "    "))
        source_lines[-1] += ";"
        source_lines.append("")

    source_lines.extend([
        "const ShaderStringEntry shader_string_entries[] = {",
    ])
    for relative_path, var_name, _ in file_entries:
        file_name = relative_path.rsplit('/', 1)[-1]
        source_lines.append(
            f'    {{ "{escape_c_string(relative_path)}", '
            f'"{escape_c_string(file_name)}", {var_name} }},'
        )
    source_lines.extend([
        "};",
        "",
        "const unsigned int shader_string_entries_count =",
        "    sizeof(shader_string_entries) / sizeof(shader_string_entries[0]);",
        ""
    ])

    return "\n".join(source_lines)


def process_folder(input_folder: str, output_header: str, output_source: str) -> None:
    """
    Walk through the input folder, read all files, and generate a header and
    a single source file containing the string definitions.

    Args:
        input_folder: Path to the folder containing source files.
        output_header: Path where the generated header will be written.
        output_source: Path where the generated source will be written.
    """
    if not os.path.isdir(input_folder):
        print(f"Error: '{input_folder}' is not a valid directory.", file=sys.stderr)
        sys.exit(1)

    # List of (relative path, variable name, raw content)
    file_entries = []
    seen_variables = set()

    # Walk through all shader files recursively (including subdirectories)
    for root, dirs, files in os.walk(input_folder):
        dirs.sort()
        files.sort()

        # Determine the relative path from input_folder to the current root
        rel_root = os.path.relpath(root, input_folder)
        if rel_root == '.':
            rel_root = ''

        for filename in files:
            extension = os.path.splitext(filename)[1].lower()
            if extension not in SHADER_EXTENSIONS:
                continue

            file_path = os.path.join(root, filename)

            # Build a relative path (without the input_folder prefix)
            if rel_root:
                relative_path = os.path.join(rel_root, filename)
            else:
                relative_path = filename
            relative_path = relative_path.replace(os.sep, '/')

            # Generate a valid C variable name from the relative path
            var_name = sanitize_identifier(relative_path) + "_content"

            # Read the file content (as text, assuming UTF-8 encoding)
            try:
                with open(file_path, 'r', encoding='utf-8') as f:
                    raw_content = f.read()
            except UnicodeDecodeError:
                # If not UTF-8 text, skip the file (or handle as binary - here we skip)
                print(f"Warning: Skipping non-text file '{relative_path}' (not UTF-8).")
                continue
            except Exception as e:
                print(f"Warning: Could not read '{relative_path}': {e}")
                continue

            # Store the content
            if var_name in seen_variables:
                # Duplicate variable name? This shouldn't happen with proper path conversion,
                # but if it does, we rename to avoid collision.
                orig_name = var_name
                counter = 2
                while var_name in seen_variables:
                    var_name = f"{orig_name}_{counter}"
                    counter += 1
                print(f"Note: Variable name collision for '{relative_path}', using '{var_name}' instead.")

            seen_variables.add(var_name)
            file_entries.append((relative_path, var_name, raw_content))
            print(f"Processed: {relative_path} -> {var_name}")

    if not file_entries:
        print("No valid shader files found. Header file will be empty (still created).")

    # Generate the header and source content
    file_entries.sort(key=lambda entry: entry[0])
    header_code = generate_header_content(file_entries)
    source_code = generate_source_content(file_entries)

    try:
        with open(output_header, 'w', encoding='utf-8') as f:
            f.write(header_code)
        print(f"\nHeader file successfully written to: {os.path.abspath(output_header)}")
        with open(output_source, 'w', encoding='utf-8') as f:
            f.write(source_code)
        print(f"Source file successfully written to: {os.path.abspath(output_source)}")
    except Exception as e:
        print(f"Error writing generated shader strings: {e}", file=sys.stderr)
        sys.exit(1)

def main():
    """
    Main entry point: parse command-line arguments and run the processing.
    Usage: python script.py <input_folder> [output_header]
    """
    if len(sys.argv) < 2:
        print("Usage: python script.py <input_folder> [output_header] [output_source]",
              file=sys.stderr)
        print("Example: python script.py ./my_files ./shaders_string.h "
              "./shaders_string.cpp", file=sys.stderr)
        sys.exit(1)

    input_folder = sys.argv[1]
    output_header = sys.argv[2] if len(sys.argv) >= 3 else "shaders_string.h"
    output_source = sys.argv[3] if len(sys.argv) >= 4 else "shaders_string.cpp"

    print(f"Input folder: {os.path.abspath(input_folder)}")
    print(f"Output header: {os.path.abspath(output_header)}")
    print(f"Output source: {os.path.abspath(output_source)}")
    process_folder(input_folder, output_header, output_source)
    print("Done.")

if __name__ == "__main__":
    main()