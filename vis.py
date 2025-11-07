import sys
import matplotlib.pyplot as plt
import matplotlib.patches as mpatches

def parse_problem_file(filepath):
    """
    Parses the problem state file (.city format).

    Args:
        filepath (str): The path to the problem file.

    Returns:
        dict: A dictionary containing the parsed problem data.
    """
    problem_data = {}
    with open(filepath, 'r') as f:
        lines = [line.strip() for line in f.readlines() if line.strip()]
        
        problem_data['scenario'] = int(lines[0])
        
        parts = lines[1].split()
        problem_data['N'] = int(parts[0])  # Columns
        problem_data['M'] = int(parts[1])  # Rows
        problem_data['K'] = int(parts[2])  # Metro lines
        problem_data['J'] = int(parts[3])  # Max turns
        
        metro_lines = []
        line_idx = 2
        for _ in range(problem_data['K']):
            line_parts = lines[line_idx].split()
            start = (int(line_parts[0]), int(line_parts[1]))
            end = (int(line_parts[2]), int(line_parts[3]))
            metro_lines.append({'start': start, 'end': end})
            line_idx += 1
        problem_data['metro_lines'] = metro_lines
            
        if problem_data['scenario'] == 2:
            problem_data['P'] = int(parts[4])
            popular_cells = []
            popular_parts = lines[line_idx].split()
            for i in range(0, len(popular_parts), 2):
                popular_cells.append((int(popular_parts[i]), int(popular_parts[i+1])))
            problem_data['popular_cells'] = popular_cells
        else:
            problem_data['P'] = 0
            problem_data['popular_cells'] = []
            
    return problem_data

def parse_solution_file(filepath):
    """
    Parses the solution file (.metromap format).

    Args:
        filepath (str): The path to the solution file.

    Returns:
        list: A list of move sequences for each metro line.
    """
    with open(filepath, 'r') as f:
        lines = [line.strip() for line in f.readlines() if line.strip()]
    
    all_moves = []
    for line in lines:
        parts = line.split()
        if parts and parts[-1] == '0':
            all_moves.append(parts[:-1]) # Exclude the trailing '0'
    return all_moves

def reconstruct_paths(start_points, all_moves):
    """
    Reconstructs the full (x, y) path for each metro line from its moves.

    Args:
        start_points (list): A list of starting (x, y) coordinates.
        all_moves (list): A list of move sequences.

    Returns:
        list: A list of paths, where each path is a list of (x, y) tuples.
    """
    paths = []
    for start_pos, moves in zip(start_points, all_moves):
        path = [start_pos]
        x, y = start_pos
        for move in moves:
            if move == 'R':
                x += 1
            elif move == 'L':
                x -= 1
            elif move == 'D':
                y += 1
            elif move == 'U':
                y -= 1
            path.append((x, y))
        paths.append(path)
    return paths

def visualize(problem_data, paths):
    """
    Generates and displays a plot of the metro map.

    Args:
        problem_data (dict): The parsed problem data.
        paths (list): The reconstructed paths for each metro line.
    """
    N = problem_data['N']
    M = problem_data['M']
    K = problem_data['K']
    
    # Create a figure with a size proportional to the grid
    fig, ax = plt.subplots(figsize=(max(8, N/2), max(8, M/2)))
    ax.set_title('Metro Map Visualization', fontsize=16)

    # Use a colormap for distinct line colors (FIXED: DeprecationWarning)
    colors = plt.get_cmap('gist_rainbow', K)

    # Plot popular cells first to keep them in the background
    if problem_data.get('popular_cells'):
        pop_x, pop_y = zip(*problem_data['popular_cells'])
        ax.scatter(pop_x, pop_y, s=200, c='gold', marker='*', ec='black', zorder=2, label='Popular Cell')

    # Plot each metro line
    for i, path in enumerate(paths):
        start_pos = problem_data['metro_lines'][i]['start']
        end_pos = problem_data['metro_lines'][i]['end']
        
        # Unzip path coordinates for plotting
        path_x, path_y = zip(*path)
        
        line_color = colors(i / K)
        
        # Plot the path
        ax.plot(path_x, path_y, color=line_color, linewidth=3, alpha=0.8, label=f'Line {i}', zorder=3)
        
        # Plot start (circle) and end (square) points (FIXED: TypeError)
        ax.plot(start_pos[0], start_pos[1], 'o', c=line_color, markersize=12, markeredgecolor='black', zorder=4)
        ax.plot(end_pos[0], end_pos[1], 's', c=line_color, markersize=12, markeredgecolor='black', zorder=4)

    # Configure the grid and axes
    ax.set_xlim(-0.5, N - 0.5)
    ax.set_ylim(-0.5, M - 0.5)
    ax.set_xticks(range(N))
    ax.set_yticks(range(M))
    ax.set_xticklabels(range(N))
    ax.set_yticklabels(range(M))
    ax.set_aspect('equal', adjustable='box')
    ax.grid(True, which='both', linestyle='--', linewidth=0.5)
    
    # Invert Y-axis to have (0,0) at the top-left corner
    ax.invert_yaxis()

    # Create a legend
    start_patch = mpatches.Patch(color='gray', label='Start (Circle)')
    end_patch = mpatches.Patch(color='gray', label='End (Square)')
    handles, labels = ax.get_legend_handles_labels()
    handles.extend([start_patch, end_patch])
    ax.legend(handles=handles, bbox_to_anchor=(1.05, 1), loc='upper left')

    plt.tight_layout(rect=[0, 0, 0.85, 1]) # Adjust layout to make room for legend
    plt.show()


if __name__ == "__main__":
    if len(sys.argv) != 3:
        print("Usage: python visualize_metro_map.py <problem_file.city> <solution_file.txt>")
        sys.exit(1)
        
    problem_filepath = sys.argv[1]
    solution_filepath = sys.argv[2]
    
    try:
        problem = parse_problem_file(problem_filepath)
        moves = parse_solution_file(solution_filepath)
        
        if len(moves) != problem['K']:
             print(f"Warning: Solution file has {len(moves)} paths, but problem file expects {problem['K']}.")

        start_points = [line['start'] for line in problem['metro_lines']]
        
        reconstructed_paths = reconstruct_paths(start_points, moves)
        
        visualize(problem, reconstructed_paths)

    except FileNotFoundError as e:
        print(f"Error: File not found - {e.filename}")
        sys.exit(1)
    except Exception as e:
        print(f"An error occurred: {e}")
        sys.exit(1)

