% Copyright (c) 2026, Systems and Standards Group, Institute of Energy Conversion, University of Delaware
%
% Regenerate the emulator's paged-data C code and the CAPL decoders from the field tables.
% Run from the repository root:  octave-cli "code gen/regenerate.m"
% Needs Octave's io package (pkg install -forge io). Only the sections between the ///> and ///<
% markers are rewritten; everything else in ids_handler.c and j3072_handler.c is kept as it is.
%
% The Python decoders of the LIN-CP parser GUI come from the same generator:
%   gen_field_code(1, 'code gen/field table pub PYTHON.ods', 'code gen/ids-template-PY.py', <output>, 'yes', false, 'PYTHON')
%   gen_field_code(2, 'code gen/field table pub PYTHON.ods', 'code gen/J3072-template-PYTHON.py', <output>, 'yes', false, 'PYTHON')

pkg load io
addpath('code gen')

c_files = {'ids_handler.c', 'j3072_handler.c'};
for k = 1:2
  template = [c_files{k}, '.template'];
  copyfile(c_files{k}, template);   % the generator may not overwrite its own input
  gen_field_code(k, 'code gen/field table pub.ods', template, c_files{k}, 'yes', false, 'C');
  delete(template);
end

gen_field_code(1, 'code gen/field table pub CAPL.ods', 'code gen/ids-template.can', 'code gen/ids.can', 'yes', false, 'CAPL');
gen_field_code(2, 'code gen/field table pub CAPL.ods', 'code gen/j3072-template.can', 'code gen/j3072.can', 'yes', false, 'CAPL');
