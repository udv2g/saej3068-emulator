% Copyright (c) 2026, Systems and Standards Group, Institute of Energy Conversion, University of Delaware
function [defined_pages, array] = gen_page_array(rawarr, ident)

array = [];

defined_pages = [];

	max_rows = size(rawarr)(1);
	tot_rows = 0;

	row = 2;
	while row <= max_rows && ~isempty(rawarr(row,2){1})
		if ~strcmp(rawarr(row,1){1}, '!!')	%ignore if '!!' in Revised column
			tot_rows = row;
			page = rawarr(row,2){1};
			if ~ismember(page,defined_pages)
				defined_pages = [defined_pages, page];
			end
		end
		row++;
	end

	for page = defined_pages
		index = 1;
		for row = [2:tot_rows]
			if rawarr(row,2){1} == page && ~strcmp(rawarr(row,1){1}, '!!')
				[struct.page_number, struct.stage, struct.multipage, struct.start_position, struct.end_position, struct.bit_start, struct.bytes_bits, struct.label, struct.scale, struct.offset, struct.unit] = parse_row(rawarr, row, ident);
				struct.version = page_version(rawarr(row,1){1});
				array{page}(index) = struct;
				index++;
			end
		end
	end
end

function v = page_version(revised)	%'252' in the Revised column: the page exists only in Protocol Version 252 (J3068/2)
	v = 0;
	if isnumeric(revised) && ~isempty(revised) && revised == 252
		v = 252;
	elseif ischar(revised) && strcmp(strtrim(revised), '252')
		v = 252;
	end
end
