Fairly simple code this

Add any flags you want in the flags/ folder, they can be of types .png, .jpg, .jpeg, .tga or .bmp, notably not .dds files however.
Then in countries.json, add the dynamic/cosmetic/regular countries you want. 
Dynamics require just a tag and RGB colours, cosmetics can also have localisation (optional), but regular countries require graphical_culture, graphical_culture_2d, capital. 
ideology and elections_allowed are optional and only used when writing history files.
Speaking of which, the code will only create a history file if the country doesn't already have one.

There's also flags at the top of countries.json that change the code's functionality:
 - print_[file]_logs if set will cause the program to print progress bars to the terminal. Should be set to false if you're not using a terminal application such as Python IDLE.
 - write_flags if set will cause the program to generate all the flags at the end of the run. This is the part of the program that takes the longest so it's toggleable.
 - create_flags_for_every_ideology defines whether to create a flag for every ideology or whether to use default flags.
 - use_macro_ideologies will allow you to use a macro ideology ("leftist", "leftism", "democratic", "democracy", "rightist", "rightism") instead of copying the same flag/loc multiple times.
 
 To run the code, you can either run the .py file or the .exe file.