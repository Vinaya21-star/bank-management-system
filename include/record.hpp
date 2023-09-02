#pragma once

#include <string>
#include <vector>

// Turns a list of fields into one line of text and back.
//
// The line is the fields separated by commas, then a checksum of everything
// before it:  A,1,savings,250,Rao\c Asha,b2df7bfd
//
// Commas and line breaks inside a field are written as \c, \n and \r, and a
// backslash as \\. So a comma always separates fields and a line break always
// ends a record, whatever is in a customer's name.

std::string encode_record(const std::vector<std::string>& fields);

// Throws StorageError if the line isn't exactly what encode_record wrote.
std::vector<std::string> decode_record(const std::string& line);
