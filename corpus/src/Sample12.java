public class Sample12 {
    private final int value = 12;
    public int add(int x) { return value + x; }
    public static void main(String[] args) {
        System.out.println(new Sample12().add(1));
    }
}
