% Copyright (c) 2026, Systems and Standards Group, Institute of Energy Conversion, University of Delaware
function gen_xmit_switch(file_handle, ident, stage, defined_pages, array, gen_define, FPTR, slash)

	first = true;
	pages_sent = 0; %Num counts the pages after the control page (page 0), the CRC page not included (proposed erratum, not yet balloted)

	string_pages_to_send = [];

	switch slash
	case 1
		stages_ = {"id", "data"};
		stages = {"ids", "data"};
	case 2
		stages_ = {"cert", "sunspec"};
		stages = {"cert", "sunspec"};
	otherwise
		return
end

	define_name = [ 'NUM_', toupper(stages_{stage +1}), '_PGS2SND' ]; %toupper(ident), '_',

	string_pages_to_send = [string_pages_to_send, sprintf("uint8_t %s_pages_to_send[%s] = { 0, ", stages_{stage +1}, define_name)];

	stage_pages = [];
	crc_pages = [];
	v2_pages = [];	%pages that exist only in Protocol Version 252 ('252' in the Revised column)
	for page = defined_pages
		if array{page}(1).stage == -2
			crc_pages = [crc_pages, page];
		end
		if array{page}(1).stage == stage
			if first
				start_page = page;
				first = false;
			end
			pages_sent++;
			end_page = page;
			stage_pages = [stage_pages, page];
			if array{page}(1).version == 252
				v2_pages = [v2_pages, page];
			end
			string_pages_to_send = [string_pages_to_send, sprintf("%d, ", page)];
		end
	end
	for page = crc_pages	%the CRC page goes last; the control page's Num does not count it
		string_pages_to_send = [string_pages_to_send, sprintf("%d, ", page)];
	end
	string_pages_to_send = [string_pages_to_send, sprintf("};\n")];

	start_page
	end_page
	pages_sent

	if gen_define
		fprintf(file_handle, "#define %s %d\n", define_name, 1 + pages_sent + numel(crc_pages));	%the array holds the control page, the stage pages and the CRC page
		fprintf(file_handle, "%s", string_pages_to_send);
		return
	end

	num_comment = "pages to be sent after the control page";
	if ~isempty(crc_pages)
		num_comment = [num_comment, "; the CRC page is not counted"];
	end

	fprintf(file_handle, "  switch(page) {\n");
	fprintf(file_handle, "    case 0:\n");
	fprintf(file_handle, "      buffer[0] = %s;\n", [ident '_',{'id','j3072'}{slash},'_status[ch]']);
	if isempty(v2_pages)
		fprintf(file_handle, "      buffer[1] = %2d; //%s\n", pages_sent, num_comment);
		fprintf(file_handle, "      buffer[2] = %2d; //first (non zero) page\n", start_page);
		fprintf(file_handle, "      buffer[3] = %2d; //last page\n", end_page);
	else	%in /1 the pages only defined in /2 are not sent: Num and Last without them
		base_pages = stage_pages(~ismember(stage_pages, v2_pages));
		version_signal = [toupper(ident(1)), ident(2), 'SelectedVersion_', toupper(ident(1)), ident(2), 'Status'];
		fprintf(file_handle, "      buffer[2] = %2d; //first (non zero) page\n", start_page);
		fprintf(file_handle, "      if (LR(ch, l_u8, %s) == PVER_SLASH_1) { //pages only defined in /2 are not sent in /1\n", version_signal);
		fprintf(file_handle, "        buffer[1] = %2d; //%s\n", pages_sent - numel(v2_pages), num_comment);
		fprintf(file_handle, "        buffer[3] = %2d; //last page\n", base_pages(end));
		fprintf(file_handle, "      } else  {\n");
		fprintf(file_handle, "        buffer[1] = %2d; //%s\n", pages_sent, num_comment);
		fprintf(file_handle, "        buffer[3] = %2d; //last page\n", end_page);
		fprintf(file_handle, "      }\n");
	end
	if isempty(crc_pages)
		fprintf(file_handle, "      buffer[4] = 0x00; //CRC neither sent nor read\n");
	else
		fprintf(file_handle, "      buffer[4] = 0x10; //CRC status: CRC page sent, the peer's CRC is not checked (J3068/1 6.1.10, 6.1.63)\n");
	end
	fprintf(file_handle, "      mask = 0b0000011;\n");
	if ~isempty(crc_pages)
		fprintf(file_handle, "      xmit_stage_buffer_idx[ch] = 0;   //a new cycle: the CRC covers this cycle's pages only (J3068/1 7.3.1.1)\n");
	end
	fprintf(file_handle, "      break;\n");

	string_position = 0;

	for page = stage_pages
		fprintf(file_handle, "    case %d:\n",page);
		mask = 0b1111111;	%start assuming all bytes are unused
		last_bitfield_byte = -1;
		first_string = true;
			for index = [1:size(array{page})(2)]
				bytes_bits = array{page}(index).bytes_bits;
				if ~isempty(array{page}(index).bit_start)
					disp("bitfield")
					if last_bitfield_byte != array{page}(index).start_position
						fprintf(file_handle, "      buffer[%d] = 0xFF;\n", array{page}(index).start_position);
						last_bitfield_byte = array{page}(index).start_position;
						mask = bitset(mask, 8 - (array{page}(index).start_position + 1), 0);
					end
					fprintf(file_handle, "      buffer[%d] &= ~((~%s & 0b%s) << %d);\n", array{page}(index).start_position, ["(act_", stages{stage +1}, "_xmit[ch]->v).", array{page}(index).label], dec2bin((2^(bytes_bits)-1),8), array{page}(index).bit_start);
				else
					switch bytes_bits
						case {1, 2, 3, 4}
							fprintf("%d byte scaler\n", bytes_bits);
							for i = [1: bytes_bits]
								if i == 1
									shift_string = '';
								else
									shift_string = sprintf(" >> %d", 8*(i-1));
								end
								fprintf(file_handle, "      buffer[%d] = (%s) & 0xFF;\n", array{page}(index).start_position + i - 1, [["(act_", stages{stage +1}, "_xmit[ch]->v).", array{page}(index).label] shift_string]);
								mask = bitset(mask, 8 - (array{page}(index).start_position + i), 0);
							end
						otherwise
							disp("string/array")
							if ~first_string
								fdisp(file_handle, "      copy_buffer_data(source_ptr, dest_ptr, copy_size, false); //call copy on previous string data");
							end
							first_string = false;
							fprintf(file_handle, "      source_ptr = (uint8_t %s) %s", FPTR, ["(act_", stages{stage +1}, "_xmit[ch]->s).", array{page}(index).label]);
							if string_position ~= 0
								fprintf(file_handle, " + %d",string_position);
							end
							fprintf(file_handle, ";\n");
							if array{page}(index).start_position ~= 0
								fprintf(file_handle, "      dest_ptr = buffer + %d;\n", array{page}(index).start_position);
							end
							if array{page}(index).end_position - array{page}(index).start_position ~= 6 %end-start+1 ~= 7
								fprintf(file_handle, "      copy_size = %d;\n", array{page}(index).end_position - array{page}(index).start_position +1);
							end
							string_position += array{page}(index).end_position - array{page}(index).start_position + 1;
							if string_position == array{page}(index).bytes_bits
								string_position = 0;
							end
							string_bytes = array{page}(index).end_position - array{page}(index).start_position + 1
							mask = bitand(mask, bitcmp(bitshift((2^(string_bytes)-1), 7-string_bytes-array{page}(index).start_position),7))
						end
				end
			end
			if mask ~= 0	%not all bytes used
				fprintf(file_handle, "      mask = 0b%s;\n", dec2bin(mask,7)) %dec2bin(2^(7-(array{page}(index).end_position + 1))-1,7)
			end
		fprintf(file_handle, "      break;\n");
	end

	for page = crc_pages	%J3068/1 7.3.1.1: CRC-32 of every page sent after the control page, page numbers included
		crc_label = ["(act_", stages{stage +1}, "_xmit[ch]->v).", array{page}(1).label];
		fprintf(file_handle, "    case %d:\n", page);
		fprintf(file_handle, "      %s = crc32(xmit_stage_buffer[ch], xmit_stage_buffer_idx[ch]);\n", crc_label);
		for i = [1: array{page}(1).bytes_bits]
			if i == 1
				shift_string = '';
			else
				shift_string = sprintf(" >> %d", 8*(i-1));
			end
			fprintf(file_handle, "      buffer[%d] = (%s%s) & 0xFF;\n", array{page}(1).start_position + i - 1, crc_label, shift_string);
		end
		fprintf(file_handle, "      mask = 0b%s;\n", dec2bin(2^(7 - array{page}(1).start_position - array{page}(1).bytes_bits) - 1, 7));
		fprintf(file_handle, "      break;\n");
	end
	fprintf(file_handle, "  }\n");

end
